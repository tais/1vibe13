// The team's vehicles on the map of a co-op server: getting in, driving off with mercs of
// both players, Skyrider's flight, his bill, his questions, and a helicopter that is gone.
// Real vehicles, squads, groups and routes; no rule of the vehicles is replaced. One case
// is the car in a loaded sector, and one more how it leaves that through stock's exit menu.
// Each case runs in its own process.
#include "DedicatedCoopVehicles.h"
#include "DedicatedCoopBattleView.h"
#include "DedicatedCoopCampaignGroups.h"
#include "DedicatedCoopExitGrid.h"
#include "DedicatedCoopRoutes.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopTravel.h"
#include "DedicatedServerOptions.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "Dialogue Control.h"
#include "Game Clock.h"
#include "Game Events.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "gameloop.h"
#include "Isometric Utils.h"
#include "LaptopSave.h"
#include "Map Screen Helicopter.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface.h"
#include "MemMan.h"
#include "MessageBoxScreen.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "PreBattle Interface.h"
#include "Quests.h"
#include "random.h"
#include "renderworld.h"
#include "Render Fun.h"
#include "screenids.h"
#include "Interface.h"
#include "Interface Control.h"
#include "Simulation Commands.h"
#include "Simulation Command Legacy.h"
#include "structure.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "Strategic Movement.h"
#include "Strategic Pathing.h"
#include "StrategicGroupHost.h"
#include "strategic.h"
#include "strategicmap.h"
#include "Sys Globals.h"
#include "TacticalActor.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Vehicles.h"
#include "World Tile Map.h"
#include "worlddef.h"
#include "worldman.h"
#include <Engine/Core/SimulationRandom.h>
#include <Multiplayer/CoopBattleView.h>
#include <Multiplayer/CoopBook.h>
#include <Multiplayer/CoopTacticalPreview.h>
#include <vfs/Core/Location/vfs_directory_tree.h>
#include <vfs/Core/vfs.h>
#include <vfs/Core/vfs_init.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

void PaySkyriderBill();   // Map Screen Helicopter.cpp keeps it to itself

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }
extern BOOLEAN fInMapMode;

namespace
{
using CoopSession::CoopHelicopterGrounded;
using CoopSession::CoopVehicle;
using CoopSession::CoopVehicleQuestionKind;
using CoopSession::CoopVehicleRefusal;
using CoopSession::CoopVehicleSector;

int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)
constexpr UINT32 Minute = 1875;
constexpr INT8 AnotherSquad = static_cast<INT8>(FIRST_SQUAD + 1);

TacticalActor& Actor(unsigned slot, UINT8 profile, UINT8 x, UINT8 y)
{
	auto& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{static_cast<UINT16>(slot)}; actor.identity().incarnation() = 101 + slot;
	actor.identity().profile() = profile; actor.identity().bodyType() = REGMALE;
	actor.roster().active() = TRUE; actor.roster().team() = OUR_TEAM; actor.roster().inSector() = FALSE;
	actor.deployment().setSector(x, y, 0); actor.deployment().groupId() = 0;
	actor.position().gridNo() = NOWHERE;
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.statistics().experienceLevel() = 6; actor.statistics().leadership() = 20; actor.statistics().strength() = 100;
	actor.assignment().current() = actor.assignment().previous() = NO_ASSIGNMENT;
	CHECK(AdoptJa2TacticalEntity(actor), "actor adopted");
	return actor;
}
TacticalActor& Merc(unsigned slot, INT8 squad, UINT8 x, UINT8 y)
{
	auto& merc = Actor(slot, static_cast<UINT8>(21 + slot), x, y);
	CHECK(AddCharacterToSquad(&merc, squad) && merc.assignment().current() == squad, "merc joins a real squad");
	return merc;
}
std::unique_ptr<CoopSession::CoopVehiclesPage> Page()
{
	auto page = std::make_unique<CoopSession::CoopVehiclesPage>();
	CHECK(CaptureDedicatedCoopVehicles(*page), "the page can be written");
	CoopSession::CoopBookWriter bytes;
	CHECK(CoopSession::WriteCoopVehiclesPage(*page, bytes), "and sent");
	return page;
}

// The same map for the players: who may send the car, its way, and who gets out of it.
CoopSession::CoopRoutesOnMap Routes(const CoopSession::CoopBookView& view)
{
	CoopSession::CoopRoutesOnMap map;
	CoopSession::CoopBookPublisher book;
	WriteDedicatedCoopRoutes(view, book);
	book.flush({}, 1, [&](const std::uint8_t* data, std::size_t size) {
		CoopSession::CoopBookPage page;
		CHECK(CoopSession::DecodeCoopBookPage(data, size, page) && CoopSession::ReadCoopRoutes(page.bytes, map), "the routes can be read");
		return true;
	});
	return map;
}
CoopSession::CoopBookAnswer Send(const CoopSession::CoopBookView& view, const CoopSession::CoopRouteOrder& route)
{
	CoopSession::CoopBookWriter out;
	CoopSession::WriteCoopRouteOrder(route, out);
	CoopSession::CoopBookOrder order;
	order.kind = CoopSession::CoopRouteOrderKind; order.bytes = out.bytes();
	return RunDedicatedCoopRouteOrder(view, order);
}
CoopSession::CoopBookAnswer Send(const CoopSession::CoopBookView& view, const CoopSession::CoopSquadSplitOrder& split)
{
	CoopSession::CoopBookWriter out;
	CoopSession::WriteCoopSquadSplitOrder(split, out);
	CoopSession::CoopBookOrder order;
	order.kind = CoopSession::CoopSquadSplitOrderKind; order.bytes = out.bytes();
	return RunDedicatedCoopSquadSplitOrder(view, order);
}
void CarOnTheMap(INT32 hummer, TacticalActor& body, TacticalActor& first, TacticalActor& second, TacticalActor& third)
{
	using CoopSession::CoopBookOutcome;
	const auto one = GetJa2TacticalEntityId(first), two = GetJa2TacticalEntityId(second), three = GetJa2TacticalEntityId(third),
		itself = GetJa2TacticalEntityId(body);
	const auto car = GetJa2StrategicGroupId(pVehicleList[hummer].ubMovementGroup);
	const auto viewOf = [&](std::uint8_t number) {
		CoopSession::CoopBookView view;
		view.strategic = true;
		view.player[0] = number;
		CoopSession::PeerIdentity a{}, b{};
		a[0] = 1; b[0] = 2;
		view.owners = {{one, a}, {two, b}, {three, b}};
		return view;
	};
	// It drives from A9 to A10 with a merc of each player.
	auto map = Routes(viewOf(1));
	CHECK(map.squad(car) && map.squad(car)->mayOrder && map.squad(car)->onTheRoad && map.squad(car)->way.size() == 2 &&
		map.squad(car)->way[0].sector == CoopSession::CoopRouteSector{9, 1} && map.squad(car)->way[1].sector == CoopSession::CoopRouteSector{10, 1},
		"the car's way is on the page");
	CHECK(map.merc(itself) && !map.merc(itself)->mayTake && map.merc(one)->mayTake && !map.merc(two)->mayTake, "and who may take whom out of it");
	map = Routes(viewOf(3));
	CHECK(map.squad(car) && !map.squad(car)->mayOrder, "the car itself is nobody's: a player with nobody in it does not send it");
	const auto groups = std::make_unique<CoopSession::CoopCampaignGroups>();
	CHECK(!CaptureDedicatedCoopCampaignGroups(*groups), "the groups are known");
	const auto people = DedicatedCoopSquadMembers(*groups, car);
	CHECK(people.size() == 2 && std::count(people.begin(), people.end(), one) == 1 && std::count(people.begin(), people.end(), two) == 1 &&
		DedicatedCoopSquadMembers(*groups, {}).empty(), "whoever asks for its people hears nothing of the car");
	CoopSession::CoopRouteOrder route;
	route.groups = {car}; route.from = {9, 1}; route.onTheRoad = true;
	auto answer = Send(viewOf(3), route);
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && pVehicleList[hummer].fBetweenSectors, "nor calls it back");
	// The fixture's script knows a second arrival only in A10.
	SectorInfo[SECTOR(9, 1)].fSurfaceWasEverPlayerControlled = FALSE;
	answer = Send(viewOf(2), route);
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == CoopSession::CoopRouteEnded && !pVehicleList[hummer].fBetweenSectors &&
		!first.deployment().isBetweenSectors() && !body.deployment().isBetweenSectors() && pVehicleList[hummer].sSectorX == 9 &&
		body.deployment().sectorX() == 9 && !pVehicleList[hummer].pMercPath, "in the minute it left it stands there again, with everybody in it");
	if (failures) return;
	map = Routes(viewOf(1));
	CHECK(map.squad(car) && !map.squad(car)->onTheRoad && map.squad(car)->way.size() == 1, "without a way");

	// The second player's merc is to walk, the car goes: nobody but them says so.
	CoopSession::CoopSquadSplitOrder split;
	split.sector = {9, 1}; split.vehicles = {static_cast<std::uint8_t>(hummer)}; split.going = {one};
	answer = Send(viewOf(1), split);
	CHECK(answer.outcome == CoopBookOutcome::Refused && second.assignment().current() == VEHICLE, "nobody puts the other player's merc out");
	split.going = {three};
	CHECK(Send(viewOf(2), split).outcome == CoopBookOutcome::Stale && third.assignment().current() == AnotherSquad, "no car goes without anybody in it");
	split.going = {one};
	answer = Send(viewOf(2), split);
	CHECK(answer.outcome == CoopBookOutcome::Applied && first.assignment().current() == VEHICLE && second.assignment().current() == AnotherSquad &&
		GetNumberInVehicle(hummer) == 1 && second.deployment().groupId() != car.slot, "their own gets out, to the squad that stays");
	split.vehicles.clear();
	answer = Send(viewOf(1), split);
	CHECK(answer.outcome == CoopBookOutcome::Applied && first.assignment().current() < ON_DUTY && first.assignment().current() != AnotherSquad &&
		!GetNumberInVehicle(hummer), "who goes on foot leaves the car standing");
	// Without this the server knew no squad at all any more, and nobody could go anywhere.
	const char* const unknown = CaptureDedicatedCoopCampaignGroups(*groups);
	CHECK(!unknown && body.deployment().groupId() == car.slot && DedicatedCoopSquadMembers(*groups, car).empty(),
		"the empty car is still where its group is");
	if (unknown) std::printf("%s\n", unknown);
	if (failures) return;

	// An empty car, then one without fuel.
	map = Routes(viewOf(1));
	CHECK(map.squad(car) && map.merc(itself) && map.merc(itself)->reason == 32, "stock says why an empty car does not go");
	route.onTheRoad = false; route.stops = {{10, 1}};
	answer = Send(viewOf(1), route);
	CoopSession::CoopRouteRefusalSaid said;
	CHECK(answer.outcome == CoopBookOutcome::Refused && CoopSession::ReadCoopRouteRefusal(answer.detail, said) && said.sentence == 32 &&
		!pVehicleList[hummer].fBetweenSectors, "nor when somebody asks it to");
	CHECK(BoardDedicatedCoopVehicle(one, static_cast<std::uint8_t>(hummer)) == CoopVehicleRefusal::None, "in again");
	const INT16 fuel = body.vitals().breathReduction();
	body.vitals().breathReduction() = 0;
	answer = Send(viewOf(1), route);
	CHECK(answer.outcome == CoopBookOutcome::Refused && CoopSession::ReadCoopRouteRefusal(answer.detail, said) && said.sentence == 42 &&
		!pVehicleList[hummer].fBetweenSectors, "without fuel it stays");
	body.vitals().breathReduction() = fuel;
	answer = Send(viewOf(1), route);
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == CoopSession::CoopRouteSet && pVehicleList[hummer].fBetweenSectors &&
		first.deployment().isBetweenSectors() && body.deployment().isBetweenSectors() && !second.deployment().isBetweenSectors(), "with fuel it drives off again");
}

// The bought Hummer in A9, with its own body, and two squads beside it.
int OnTheRoad()
{
	auto& first = Merc(0, FIRST_SQUAD, 9, 1);
	auto& second = Merc(1, AnotherSquad, 9, 1);
	auto& third = Merc(2, AnotherSquad, 9, 1);
	const INT32 hummer = AddVehicleToList(9, 1, 0, HUMMER);
	CHECK(hummer >= 0 && VehicleIdIsValid(hummer), "stock has the Hummer");
	if (failures) return 1;
	const auto vehicle = static_cast<std::uint8_t>(hummer);
	const auto one = GetJa2TacticalEntityId(first), two = GetJa2TacticalEntityId(second), three = GetJa2TacticalEntityId(third);

	CHECK(Page()->vehicles.empty(), "nobody hears of a vehicle they did not buy");
	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::OutOfReach, "nor gets into it");
	SetFactTrue(FACT_OK_USE_HUMMER);
	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::NeverManned && first.assignment().current() == FIRST_SQUAD,
		"a car without its own body is boarded in its sector first");
	auto& body = Actor(4, HUMMER, 9, 1);
	body.status().flags() |= SOLDIER_VEHICLE;
	body.vehicleState().tacticalVehicleId() = static_cast<INT8>(hummer);
	// A car keeps its fuel in hundredths of a percent, and shows it as breath.
	body.vitals().breathReduction() = 7300; body.vitals().breath() = 73; body.vitals().health() = 60;
	{
		const auto page = Page();
		const CoopVehicle* const seen = page->find(vehicle);
		CHECK(seen && seen->usable && seen->type == HUMMER && seen->x == 9 && seen->y == 1 && !seen->between && seen->fuel == 73 &&
			seen->health == 60 && seen->mostHealth == 100 && seen->seats == 3 && !seen->aboard() && seen->driver == CoopVehicle::NoSeat &&
			seen->body == GetJa2TacticalEntityId(body) && seen->group.valid(), "the page tells how the bought one is");
	}
	CHECK(BoardDedicatedCoopVehicle({one.slot, one.incarnation + 1}, vehicle) == CoopVehicleRefusal::MercUnavailable, "somebody else by now");
	CHECK(BoardDedicatedCoopVehicle(GetJa2TacticalEntityId(body), vehicle) == CoopVehicleRefusal::MercUnavailable, "a car is no passenger");
	CHECK(BoardDedicatedCoopVehicle(one, 7) == CoopVehicleRefusal::OutOfReach, "there is no such vehicle");
	first.vitals().health() = OKLIFE - 1;
	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::MercUnavailable, "nobody who can't walk");
	first.vitals().health() = 100;
	first.assignment().current() = ASSIGNMENT_REBELCOMMAND;
	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::MercUnavailable, "nor who works for the rebels");
	first.assignment().current() = ASSIGNMENT_MINIEVENT; first.assignment().miniEventHoursRemaining() = 3;
	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::MercUnavailable, "or is off on their own");
	CHECK(DedicatedCoopMayRide(first) == CoopVehicleRefusal::MercUnavailable, "their menu has no such line then");
	first.assignment().miniEventHoursRemaining() = 0; first.assignment().current() = FIRST_SQUAD;
	CHECK(DedicatedCoopMayRide(first) == CoopVehicleRefusal::None, "now it has");
	first.deployment().setSector(10, 1, 0);
	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::OutOfReach, "nor from the next sector");
	first.deployment().setSector(9, 1, 0);
	if (failures) return 1;

	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::None && first.assignment().current() == VEHICLE &&
		first.deployment().vehicleId() == hummer, "the first merc gets in");
	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::None && GetNumberInVehicle(hummer) == 1, "twice changes nothing");
	CHECK(BoardDedicatedCoopVehicle(two, vehicle) == CoopVehicleRefusal::None && second.assignment().current() == VEHICLE,
		"and so does one of the other player's squad");
	GROUP* const group = GetGroup(pVehicleList[hummer].ubMovementGroup);
	CHECK(group && group->fVehicle && first.deployment().groupId() == group->ubGroupID && second.deployment().groupId() == group->ubGroupID,
		"both ride with the vehicle's group");
	CHECK(third.assignment().current() == AnotherSquad, "the rest of the squad stays");
	{
		const auto page = Page();
		const CoopVehicle* const seen = page->find(vehicle);
		CHECK(seen && seen->aboard() == 2 && seen->seatOf(one) == 0 && seen->seatOf(two) == 1 && seen->driver == 0,
			"who sits where, and who drives");
		CHECK(page->carrying(two) == seen && page->carrying(three) == nullptr, "found by the merc");
	}
	gNewVehicle[HUMMER].iNewSeatingCapacities = 2;
	CHECK(BoardDedicatedCoopVehicle(three, vehicle) == CoopVehicleRefusal::Full && third.assignment().current() == AnotherSquad, "no seat left");
	gNewVehicle[HUMMER].iNewSeatingCapacities = 3;
	if (failures) return 1;

	// Both ride to A10; the merc who stayed does not.
	const auto started = StartDedicatedCoopTravel(GetJa2StrategicGroupId(group->ubGroupID), 10, 1);
	CHECK(started.code == DedicatedCoopTravelStartCode::Started && group->fBetweenSectors && group->ubNextX == 10, "the Hummer drives off");
	if (failures) { std::printf("travel code %d, preflight %d\n", int(started.code), int(started.preflight.code)); return 1; }
	CHECK(pVehicleList[hummer].fBetweenSectors && first.deployment().isBetweenSectors() && second.deployment().isBetweenSectors() &&
		!third.deployment().isBetweenSectors(), "with those aboard");
	{
		const auto page = Page();
		CHECK(page->find(vehicle) && page->find(vehicle)->between && page->find(vehicle)->x == 9, "on the road, for everybody to see");
	}
	CHECK(BoardDedicatedCoopVehicle(three, vehicle) == CoopVehicleRefusal::OutOfReach, "nobody jumps onto a moving car");
	CHECK(BoardDedicatedCoopVehicle(one, vehicle) == CoopVehicleRefusal::MercUnavailable, "nor does anything on the road");
	if (!failures) CarOnTheMap(hummer, body, first, second, third);
	return 0;
}

// The same car in the sector the players see: the walk to its door, its seats, its wheel, and out again.
// Then it leaves with one merc in it, out of a battle or through the exit menu of a quiet sector.
int InSector(bool menu)
{
	auto& merc = Merc(0, FIRST_SQUAD, 9, 1);
	auto& other = Merc(1, AnotherSquad, 9, 1);
	const INT32 hummer = AddVehicleToList(9, 1, 0, HUMMER);
	auto& car = Actor(4, HUMMER, 9, 1);
	car.identity().bodyType() = HUMVEE;
	car.status().flags() |= SOLDIER_VEHICLE;
	car.vehicleState().tacticalVehicleId() = static_cast<INT8>(hummer);
	car.vitals().breathReduction() = 7300;
	const auto id = GetJa2TacticalEntityId(merc), otherId = GetJa2TacticalEntityId(other), body = GetJa2TacticalEntityId(car);

	// Open ground, with a way to every tile.
	gpWorldLevelData = nullptr;
	CHECK(AllocateWorldTileMap(static_cast<UINT32>(WORLD_MAX)), "a sector is loaded");
	SetJa2TacticalWorldSector(9, 1, 0);
	NotifyJa2TacticalWorldLoaded(1);
	InitRenderParams(0);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
	gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
	CHECK(gubWorldMovementCosts != nullptr && InitPathAI(), "stock looks for ways");
	if (failures) return 1;
	std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	APBPConstants[AP_MAXIMUM] = 100; APBPConstants[AP_MOVEMENT_FLAT] = 2;
	guiTacticalInterfaceFlags |= INTERFACE_MAPSCREEN;   // no panel is drawn here
	DB_STRUCTURE_TILE tile{};
	DB_STRUCTURE_TILE* shape[] = {&tile};
	DB_STRUCTURE person{};
	person.ubNumberOfTiles = 1;
	DB_STRUCTURE_REF refs[NUM_WORLD_DIRECTIONS];
	for (auto& ref : refs) ref = {&person, shape};
	STRUCTURE_FILE_REF file{};
	file.pDBStructureRef = refs; file.usNumberOfStructures = NUM_WORLD_DIRECTIONS;
	gAnimStructureDatabase[REGMALE][S_STRUCT].pStructureFileRef = &file;
	const UINT16 walk = DetermineSoldierAnimationSurface(&merc, WALKING);
	CHECK(walk < NUMANIMATIONSURFACETYPES, "a merc has a picture for walking");
	if (failures) return 1;
	gAnimSurfaceDatabase[walk].bStructDataType = S_STRUCT;

	const INT32 middle = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
	const auto place = [](TacticalActor& actor, INT32 grid) {
		actor.roster().inSector() = TRUE;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = grid;
		actor.position().level() = FIRST_LEVEL;
		actor.position().direction() = SOUTH; actor.pathing().desiredDirection() = SOUTH;
		actor.animationPlayback().state() = STANDING;
		actor.movement().mode() = WALKING;
		actor.actionPoints().current() = 100;
		actor.awareness().setVisibilityAndRendered(TRUE);
		actor.fireControl().selectBarrelMode(1);
	};
	place(merc, middle - 8); place(other, middle + 8); place(car, middle);
	STRUCTURE there{};
	there.fFlags = STRUCTURE_PERSON; there.usStructureID = car.identity().id().i; there.sGridNo = middle;
	gpWorldLevelData[middle].pStructureHead = &there;
	CHECK(WhoIsThere2(middle, FIRST_LEVEL) == car.identity().id(), "the car takes its tile");
	const auto page = [&] { return Page()->find(static_cast<std::uint8_t>(hummer))->riders; };
	std::uint64_t frame = 0;
	using Use = AuthoritativeVehicleUse;
	AuthoritativeVehicleCommand order;
	const auto ready = [&](TacticalEntityId who, Use use, std::uint8_t seat) {
		return PrepareAuthoritativeVehicleCommand(who, body, use, seat, order);
	};
	const auto run = [&] {
		BeginSimulationCommandFrameBudget(++frame, 1);
		return TryDispatchSimulationCommandNow(SimulationCommand{order}).status == SimulationCommandDispatchStatus::Applied;
	};

	SetFactFalse(FACT_OK_USE_HUMMER);
	CHECK(!ready(id, Use::Enter, 0), "nobody gets into a car the team has not bought");
	SetFactTrue(FACT_OK_USE_HUMMER);
	CHECK(!ready(id, Use::Leave, 0) && !ready(id, Use::Seat, 1), "nobody leaves a car or changes seats from outside");
	CHECK(!ready(id, Use::Enter, 3), "nor sits on a seat it does not have");
	CHECK(ready(id, Use::Enter, 0), "a click from afar");
	CHECK(run(), "is an order");
	CHECK(merc.pendingAction().action() == MERC_ENTER_VEHICLE && merc.pendingAction().secondaryData() == INT32(body.slot) &&
		merc.runtime().pendingAction.targetIncarnation == body.incarnation && merc.pathing().pathSize() != 0 &&
		(merc.status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) == 0, "sends the merc there, with the seat waiting");
	CHECK(merc.pathing().finalDestinationGrid() != middle, "beside it, not into it");
	CHECK(!ready(id, Use::Enter, 0), "and one walk is enough");
	if (failures) return 1;

	place(merc, merc.pathing().finalDestinationGrid());
	merc.pathing().pathIndex() = merc.pathing().pathSize() = 0;
	merc.animationIntent().clearPendingAnimations();
	CHECK(TryCompletePendingVehicleCommand(merc) && (merc.status().flags() & SOLDIER_DRIVER) != 0 && page()[0] == id,
		"at the door the merc gets in, behind the wheel");
	CHECK(!ready(id, Use::Enter, 1), "nobody gets in twice");
	if (failures) return 1;

	TacticalEntityId moves = id;
	std::uint16_t mode = SWATTING;
	gGameExternalOptions.fAllowDrivingVehiclesInTactical = TRUE;
	CHECK(TacticalMoverFor(id, moves, mode) && moves == body && mode == WALKING, "the driver's click moves the car");
	CHECK(TacticalMoverFor(otherId, moves, mode = RUNNING) && moves == otherId && mode == RUNNING, "everybody else walks");
	gGameExternalOptions.fAllowDrivingVehiclesInTactical = FALSE;
	CHECK(!TacticalMoverFor(id, moves, mode), "unless cars stay where they are");
	// The cursor over open ground asks about the car as well, not about the merc who sits in it.
	const auto cannotMove = [&](TacticalEntityId who) {
		using namespace CoopSession;
		CoopTacticalPreviewResult asked;
		asked.request.requestId = 5;
		asked.request.shooter = who;
		asked.request.destination = middle + 6;
		asked.request.kind = CoopTacticalPreviewKind::Move;
		asked.request.aim = WALKING;
		CoopBookView view;
		view.tactical = true;
		view.player[0] = 1;
		RememberDedicatedCoopPointer(view.player, asked);
		CoopBookPublisher book;
		WriteDedicatedCoopBattlePointer(view, book);
		CoopBattlePointer answer;
		book.flush(TransportPeer{}, 1, [&](const std::uint8_t* wire, std::size_t size) {
			CoopBookPage sent;
			if (DecodeCoopBookPage(wire, size, sent) && sent.chapter == CoopBookChapter::BattleView && sent.number == CoopBattlePointerPage)
				(void)ReadCoopBattlePointer(sent.bytes, answer);
			return true;
		});
		return answer.requestId == 5 && (answer.flags & CoopPointerCannotMove) != 0;
	};
	// Stock keeps the riders on the car's own tile; this car has no place in the picture to do it by.
	const INT32 riderTile = merc.position().gridNo();
	merc.position().gridNo() = middle;
	CHECK(cannotMove(id), "the cursor says so to the driver");
	CHECK(!cannotMove(otherId), "and to nobody on foot");
	gGameExternalOptions.fAllowDrivingVehiclesInTactical = TRUE;
	CHECK(!cannotMove(id), "a car that may drive goes there");
	merc.position().gridNo() = riderTile;

	CHECK(!ready(id, Use::Seat, 0) && ready(id, Use::Seat, 2) && run() && page()[2] == id && !page()[0].valid(), "to the back seat");
	CHECK(!TacticalMoverFor(id, moves, mode), "where nobody drives");
	place(other, middle + 1);
	CHECK(ready(otherId, Use::Enter, 0), "the other player's merc takes the wheel");
	order.expectedTurnSerial += 1;
	CHECK(!run() && !page()[0].valid(), "not with an order from another turn");
	CHECK(ready(otherId, Use::Enter, 0) && run(), "but now");
	if (other.pendingAction().action() == MERC_ENTER_VEHICLE)
	{
		place(other, other.pathing().finalDestinationGrid());
		CHECK(TryCompletePendingVehicleCommand(other), "after a step or two");
	}
	CHECK(page()[0] == otherId, "at the wheel");
	CHECK(ready(id, Use::Seat, 0) && run() && page()[0] == id && page()[2] == otherId, "both change places, as in stock");

	// Off the map in it: across an edge with everybody aboard, by the road only.
	using Code = DedicatedCoopExitGridCode;
	const auto group = GetJa2StrategicGroupId(pVehicleList[hummer].ubMovementGroup);
	INT32 edge = 0;
	{
		[[maybe_unused]] auto screen = OverrideCurrentScreen(GAME_SCREEN);
		RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
		const INT32 door = merc.position().gridNo();
		while (edge < WORLD_MAX && !(GridNoOnVisibleWorldTile(edge) && GridNoNearSectorExitEdge(edge, EAST_STRATEGIC_MOVE))) ++edge;
		DedicatedCoopExitGridPlan plan;
		CHECK(PlanDedicatedCoopEdgeTraversal(group, 10, 1, plan) == Code::NotAtEdge, "the car is in the middle of the sector");
		for (TacticalActor* const one : {&merc, &other, &car}) one->position().gridNo() = edge;
		CHECK(PlanDedicatedCoopEdgeTraversal(group, 10, 1, plan) == Code::Planned && plan.memberCount == 2 && !plan.downCount && plan.edgeTravel,
			"it drives off with both players' mercs");
		CHECK(PlanDedicatedCoopExitGridTraversal(group, plan) == Code::UnsupportedGroup, "stairs are for people on foot");
		// Stock's exit menu there, for either player's merc: all of them or nobody, and over the map.
		using Refusal = CoopSession::CoopSectorExitRefusal;
		CoopSession::CoopSectorExitOrder wish;
		CoopSession::CoopSectorExitFacts facts;
		std::wstring escorted;
		wish.way = CoopSession::CoopSectorExitWay::East;
		for (const TacticalEntityId rider : {id, otherId})
		{
			wish.merc = rider;
			CHECK(CaptureDedicatedCoopSectorExit(wish, false, facts, escorted) == Refusal::None && facts.vehicle && !facts.instant && !facts.others &&
				CoopSession::CoopSectorExitMenu::offers(facts, true) && !CoopSession::CoopSectorExitMenu::offers(facts, false),
				"the menu lets the whole car go, and nobody alone");
		}
		DedicatedCoopSectorLeave leave;
		leave.merc = id; leave.way = EAST_STRATEGIC_MOVE; leave.whole = leave.load = true;
		CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && plan.memberCount == 2 && plan.edgeTravel && !plan.keepWorld,
			"nobody stays: the sector is put away and the car takes the road");
		wish.way = CoopSession::CoopSectorExitWay::Grid; wish.tile = edge;
		CHECK(CaptureDedicatedCoopSectorExit(wish, false, facts, escorted) == Refusal::Vehicle, "the menu takes no car down the stairs");
		wish.way = CoopSession::CoopSectorExitWay::East; wish.tile = -1; wish.merc = body;
		CHECK(CaptureDedicatedCoopSectorExit(wish, false, facts, escorted) == Refusal::Vehicle, "nor does the car itself ask");
		SectorInfo[SECTOR(9, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = PLAINS;
		CHECK(PlanDedicatedCoopEdgeTraversal(group, 10, 1, plan) == Code::ImpassableEdge, "a car needs a road");
		SectorInfo[SECTOR(9, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = ROAD;
		gTacticalStatus.fEnemyInSector = TRUE;
		other.vitals().health() = OKLIFE - 1;
		CHECK(PlanDedicatedCoopBattleRetreat(group, 10, 1, plan) == Code::Planned && plan.memberCount == 2 && !plan.downCount,
			"out of a battle nobody aboard is left behind");
		merc.vitals().health() = OKLIFE - 1;
		CHECK(PlanDedicatedCoopBattleRetreat(group, 10, 1, plan) == Code::MemberNotReady, "but somebody has to be awake");
		merc.vitals().health() = other.vitals().health() = 100;
		gTacticalStatus.fEnemyInSector = FALSE;
		merc.position().gridNo() = other.position().gridNo() = door; car.position().gridNo() = middle;
	}
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
	CHECK(ready(id, Use::Leave, 0) && run() && (merc.status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) == 0 &&
		merc.assignment().current() < ON_DUTY && !page()[0].valid() && merc.position().gridNo() != middle &&
		!TileIsOutOfBounds(merc.position().gridNo()), "out on a free tile, in a squad again");
	CHECK(!ready(id, Use::Leave, 0), "once");
	if (failures) return 1;
	if (menu)
	{
		// From the assignment menu while the sector stays loaded: at once, as from the map.
		const auto vehicle = static_cast<std::uint8_t>(hummer);
		car.roster().inSector() = FALSE;
		CHECK(BoardDedicatedCoopVehicle(id, vehicle) == CoopVehicleRefusal::OutOfReach && merc.assignment().current() < ON_DUTY,
			"a car without its picture here takes nobody");
		car.roster().inSector() = TRUE;
		CHECK(BoardDedicatedCoopVehicle(id, vehicle) == CoopVehicleRefusal::None && merc.assignment().current() == VEHICLE &&
			(merc.status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) != 0 && page()[0] == id, "the menu of assignments seats them");
		CHECK(ready(id, Use::Leave, 0) && run() && merc.assignment().current() < ON_DUTY && merc.position().gridNo() != middle, "and out they climb again");
		// The helicopter on the ground of the open sector waits until nobody looks at it.
		iHelicopterVehicleId = hummer;
		CHECK(BoardDedicatedCoopVehicle(id, vehicle) == CoopVehicleRefusal::SectorOpen && merc.assignment().current() < ON_DUTY, "nobody boards the helicopter here");
		iHelicopterVehicleId = -1;
		if (failures) return 1;
		[[maybe_unused]] auto screen = OverrideCurrentScreen(GAME_SCREEN);
		RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
		other.position().gridNo() = car.position().gridNo() = edge;
		DedicatedCoopSectorLeave leave;
		leave.merc = otherId; leave.way = EAST_STRATEGIC_MOVE; leave.whole = leave.load = true;
		DedicatedCoopExitGridPlan plan;
		CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && plan.keepWorld && plan.edgeTravel && !plan.retreat,
			"whoever got out keeps the sector");
		CHECK(ApplyDedicatedCoopSectorLeave(plan) == Code::Planned && other.deployment().isBetweenSectors() && !other.roster().inSector() &&
			pVehicleList[hummer].fBetweenSectors && car.deployment().isBetweenSectors() && !car.roster().inSector() &&
			merc.roster().inSector() && !merc.deployment().isBetweenSectors(), "the car is on the road, and its picture is gone here");
		const GROUP* const gone = GetGroup(pVehicleList[hummer].ubMovementGroup);
		CHECK(gone && gone->ubNextX == 10 && gone->ubNextY == 1 && !(gone->uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE), "to the next sector, as nobody who fled");
	}
	else
	{
		[[maybe_unused]] auto screen = OverrideCurrentScreen(GAME_SCREEN);
		RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
		gTacticalStatus.fEnemyInSector = TRUE;
		other.position().gridNo() = car.position().gridNo() = edge;
		DedicatedCoopExitGridPlan plan;
		CHECK(PlanDedicatedCoopBattleRetreat(group, 10, 1, plan) == Code::Planned && ApplyDedicatedCoopBattleRetreat(plan) == Code::Planned &&
			other.deployment().isBetweenSectors() && !other.roster().inSector() && pVehicleList[hummer].fBetweenSectors &&
			car.deployment().isBetweenSectors() && !car.roster().inSector() && merc.roster().inSector(),
			"the car leaves the field with its rider; whoever got out fights on");
		gTacticalStatus.fEnemyInSector = FALSE;
	}
	gpWorldLevelData[middle].pStructureHead = nullptr;
	ShutDownPathAI();
	MemFree(gubWorldMovementCosts);
	gubWorldMovementCosts = nullptr;
	ReleaseWorldTileMap();
	return 0;
}

// Skyrider in B13 with one merc aboard, and a SAM site that watches the way north-west.
INT32 Skyrider()
{
	auto& settings = gHelicopterSettings;
	settings.ubHelicopterDistanceWithoutRefuel = 6; settings.ubHelicopterTimeDelayForHoverWait = 120;
	settings.ubHelicopterBasicRepairTime = 12; settings.ubHelicopterSeriousRepairTime = 24;
	settings.usHelicopterBasicRepairCost = 1500; settings.usHelicopterSeriousRepairCost = 3000;
	gGameExternalOptions.usHelicopterBaseCostPerGreenTile = 100; gGameExternalOptions.usHelicopterBaseCostPerRedTile = 1000;
	gGameSettings.fOptions[TOPTION_SILENT_SKYRIDER] = TRUE;
	NUMBER_OF_REFUEL_SITES = 1; sRefuelSectorX[0] = 13; sRefuelSectorY[0] = 2; fRefuelingSiteKnown[0] = TRUE;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(12, 1)].usAirType |= AIRSPACE_ENEMY_ACTIVE;
	SetUpHelicopterForPlayer(13, 2, SKYRIDER, HELICOPTER);
	CHECK(VehicleIdIsValid(iHelicopterVehicleId) && fHelicopterAvailable && pVehicleList[iHelicopterVehicleId].ubMovementGroup, "Skyrider works for us");
	return iHelicopterVehicleId;
}

int Flight()
{
	auto& merc = Merc(0, FIRST_SQUAD, 13, 2);
	const auto id = GetJa2TacticalEntityId(merc);
	bool stale = false;
	CHECK(!Page()->helicopter.owned && FlyDedicatedCoopHelicopter({{13, 2}, {13, 3}}, stale) == CoopVehicleRefusal::Grounded, "no helicopter yet");
	const INT32 helicopter = Skyrider();
	if (failures) return 1;
	{
		const auto page = Page();
		const auto& heli = page->helicopter;
		CHECK(heli.owned && heli.vehicle == helicopter && heli.x == 13 && heli.y == 2 && !heli.airborne && heli.grounded == CoopHelicopterGrounded::No &&
			heli.range == 6 && heli.flown == 0 && heli.sectorMinutes == 10 && heli.safeCost == 100 && heli.unsafeCost == 1000 && heli.mercsBelow == 1 &&
			heli.refuel.size() == 1 && heli.refuel[0].available && heli.way.empty() && heli.unsafe({12, 1}) && !heli.unsafe({13, 1}),
			"all a player needs to plot a flight");
	}
	CHECK(BoardDedicatedCoopVehicle(id, static_cast<std::uint8_t>(helicopter)) == CoopVehicleRefusal::None &&
		merc.assignment().current() == VEHICLE, "a merc climbs in");
	GROUP& group = *GetGroup(pVehicleList[helicopter].ubMovementGroup);

	CHECK(FlyDedicatedCoopHelicopter({{12, 2}, {12, 3}}, stale) == CoopVehicleRefusal::NoWay && stale, "it is not where the player saw it");
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {14, 2}, {15, 2}, {16, 2}, {16, 3}}, stale) == CoopVehicleRefusal::TooFar && !stale &&
		!fHelicopterIsAirBorne && !group.fBetweenSectors && pVehicleList[helicopter].pMercPath == nullptr,
		"four sectors out leave no fuel to come back");
	SectorInfo[SECTOR(13, 2)].ubTraversability[NORTH_STRATEGIC_MOVE] = EDGEOFWORLD;
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {13, 1}}, stale) == CoopVehicleRefusal::NoWay && !fHelicopterIsAirBorne, "not off the map");
	SectorInfo[SECTOR(13, 2)].ubTraversability[NORTH_STRATEGIC_MOVE] = GROUNDBARRIER;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 2)].fEnemyControlled = TRUE;
	CHECK(DedicatedCoopHelicopterGrounded() == CoopHelicopterGrounded::EnemiesInSector &&
		FlyDedicatedCoopHelicopter({{13, 2}, {13, 3}}, stale) == CoopVehicleRefusal::Grounded, "the army holds the airport");
	StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 2)].fEnemyControlled = FALSE;
	gubHelicopterHoursToRepair = 3;
	CHECK(DedicatedCoopHelicopterGrounded() == CoopHelicopterGrounded::UnderRepair, "Waldo works on it");
	gubHelicopterHoursToRepair = 0;
	if (failures) return 1;

	// The player's own way over the mountains, not the shortest one.
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {13, 1}, {12, 1}, {12, 2}}, stale) == CoopVehicleRefusal::None && fHelicopterIsAirBorne &&
		group.fBetweenSectors && group.ubNextX == 13 && group.ubNextY == 1 && merc.deployment().isBetweenSectors(), "off he goes, over the first sector clicked");
	{
		const auto page = Page();
		const auto& heli = page->helicopter;
		const std::vector<CoopVehicleSector> way{{13, 2}, {13, 1}, {12, 1}, {12, 2}};
		CHECK(heli.airborne && heli.way == way && heli.next == CoopVehicleSector{13, 1} && !heli.overNext && heli.price(way) == 1200,
			"everybody sees the way and its price");
		CHECK(page->find(static_cast<std::uint8_t>(helicopter))->seatOf(id) != CoopVehicle::NoSeat, "and who is aboard");
	}
	CHECK(CheckFact(FACT_SKYRIDER_USED_IN_MAPSCREEN, 0), "stock remembers that he was sent somewhere");
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {13, 1}, {14, 1}}, stale) == CoopVehicleRefusal::None && group.ubNextX == 13 && group.ubNextY == 1,
		"a new way in the air keeps the leg he is on");
	CHECK(Page()->helicopter.way.back() == CoopVehicleSector{14, 1}, "and ends somewhere else");
	// He is back over the airport at once, and this hop costs nothing, so nobody gets a bill.
	gGameExternalOptions.usHelicopterBaseCostPerGreenTile = 0;
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}}, stale) == CoopVehicleRefusal::None && Page()->helicopter.way.empty() && !group.fBetweenSectors &&
		group.ubSectorX == 13 && group.ubSectorY == 2 && merc.assignment().current() == VEHICLE, "his own sector alone brings him back, with everybody aboard");
	// Sent elsewhere when he is well on his way north: he comes back over the airport first.
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {13, 1}}, stale) == CoopVehicleRefusal::None && group.fBetweenSectors, "north again");
	RestoreJa2CampaignClock((Minute + 4) * 60, (Minute + 4) * 60);
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {14, 2}}, stale) == CoopVehicleRefusal::None && group.fBetweenSectors &&
		group.ubSectorX == 13 && group.ubSectorY == 1 && group.ubNextX == 13 && group.ubNextY == 2, "he turns round");
	{
		const std::vector<CoopVehicleSector> way{{13, 1}, {13, 2}, {14, 2}};
		CHECK(Page()->helicopter.way == way, "and everybody still sees his whole way");
	}
	CHECK(DialogueQueueIsEmpty() && GetPendingNewScreen() == NO_PENDING_SCREEN, "and nothing waits for a click");
	return 0;
}

// He flew three sectors and nobody can pay him.
int Debt()
{
	auto& merc = Merc(0, FIRST_SQUAD, 13, 2);
	const auto id = GetJa2TacticalEntityId(merc);
	const INT32 helicopter = Skyrider();
	CHECK(BoardDedicatedCoopVehicle(id, static_cast<std::uint8_t>(helicopter)) == CoopVehicleRefusal::None, "a merc climbs in");
	if (failures) return 1;
	LaptopSaveInfo.iCurrentBalance = 0; iTotalAccumulatedCostByPlayer = 1200;
	CHECK(Page()->helicopter.bill == 1200, "the bill runs");
	PaySkyriderBill();
	const auto page = Page();
	CHECK(page->helicopter.owned && page->helicopter.owed == 1200 && page->helicopter.bill == 0 &&
		page->helicopter.grounded == CoopHelicopterGrounded::OwedMoney, "he flies nobody who owes him money");
	CHECK(merc.assignment().current() != VEHICLE && merc.deployment().groupId() && GetNumberInVehicle(helicopter) == 0, "everybody is put out, into a squad");
	bool stale = false;
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {13, 3}}, stale) == CoopVehicleRefusal::Grounded && !stale, "no flight");
	CHECK(BoardDedicatedCoopVehicle(id, static_cast<std::uint8_t>(helicopter)) == CoopVehicleRefusal::OutOfReach, "no boarding");
	gMercProfiles[SKYRIDER].iBalance = 0;
	CHECK(BoardDedicatedCoopVehicle(id, static_cast<std::uint8_t>(helicopter)) == CoopVehicleRefusal::None, "until he is paid");

	// The helicopter goes down: nothing on the page may keep pointing at it.
	(void)TakeSoldierOutOfVehicle(&merc);
	SkyriderDestroyed();
	const auto gone = Page();
	CHECK(!gone->helicopter.owned && gone->vehicles.empty() && DedicatedCoopHelicopterGrounded() == CoopHelicopterGrounded::Unavailable,
		"shot down, it is on no page");
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {13, 3}}, stale) == CoopVehicleRefusal::Grounded, "it flies nowhere");
	CHECK(merc.assignment().current() == VEHICLE && BoardDedicatedCoopVehicle(id, static_cast<std::uint8_t>(helicopter)) == CoopVehicleRefusal::OutOfReach,
		"and nobody who just got out of it counts as aboard");
	return 0;
}

// Shot down on the way, with a merc of each player aboard and one who stayed at home.
int ShotDown()
{
	auto& merc = Merc(0, FIRST_SQUAD, 13, 2);
	auto& other = Merc(1, AnotherSquad, 13, 2);
	auto& home = Merc(2, AnotherSquad, 13, 2);
	auto& body = Merc(3, FIRST_SQUAD, 13, 2);
	const auto id = GetJa2TacticalEntityId(merc), otherId = GetJa2TacticalEntityId(other);
	const INT32 helicopter = Skyrider();
	const auto vehicle = static_cast<std::uint8_t>(helicopter);
	// The seat in front holds somebody the last hit killed: that saves nobody behind them.
	CHECK(BoardDedicatedCoopVehicle(GetJa2TacticalEntityId(body), vehicle) == CoopVehicleRefusal::None, "somebody sits in front");
	CHECK(BoardDedicatedCoopVehicle(id, vehicle) == CoopVehicleRefusal::None && BoardDedicatedCoopVehicle(otherId, vehicle) == CoopVehicleRefusal::None,
		"both climb in");
	bool stale = false;
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {13, 1}}, stale) == CoopVehicleRefusal::None && fHelicopterIsAirBorne, "off he goes");
	if (failures) return 1;
	// The players' history and the sector they fall into are written to disk.
	const std::filesystem::path folder = std::filesystem::temp_directory_path() /
		("ja2-shot-down-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	std::filesystem::create_directories(folder / "TEMP");
	auto* const profile = new vfs::CVirtualProfile(L"_SHOT_DOWN", vfs::Path(folder.c_str()), true);
	getVFS()->getProfileStack()->pushProfile(profile);
	auto* const tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(folder.c_str()));
	CHECK(tree->init(), "the campaign has a folder");
	profile->addLocation(tree);
	CHECK(getVFS()->addLocation(tree, profile), "and may write there");
	if (failures) return 1;
	APBPConstants[AP_MAXIMUM] = 100; APBPConstants[AP_GET_WOUNDED_DIVISOR] = 4; APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
	body.vitals().health() = 0;
	SkyriderDestroyed();
	CHECK(!merc.vitals().health() && !other.vitals().health() && merc.assignment().current() == ASSIGNMENT_DEAD &&
		other.assignment().current() == ASSIGNMENT_DEAD, "nobody aboard survives");
	CHECK(home.vitals().health() == 100 && home.assignment().current() == AnotherSquad, "whoever stayed at home does");
	const auto page = Page();
	CHECK(!page->helicopter.owned && page->vehicles.empty() && !page->carrying(id) && !page->carrying(otherId), "the page knows no helicopter and no riders");
	CHECK(GetPendingNewScreen() == NO_PENDING_SCREEN, "nothing waits for a click");
	iTotalHeliDistanceSinceRefuel = 5;
	SkyriderDestroyed();
	CHECK(iTotalHeliDistanceSinceRefuel == 5, "the end of the crash's sound is no second crash");
	std::error_code ignored;
	std::filesystem::remove_all(folder, ignored);
	return 0;
}

int Questions()
{
	auto& merc = Merc(0, FIRST_SQUAD, 14, 2);
	const auto id = GetJa2TacticalEntityId(merc);
	CHECK(!AskDedicatedCoopAboutPassengers() && !AskDedicatedCoopAboutHelicopterRepair(), "a single player gets stock's boxes");
	CHECK(!DedicatedCoopVehicleQuestion().number, "and nobody else is asked");
	DedicatedServerOptions options;
	options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);

	const INT32 helicopter = Skyrider();
	gHelicopterSettings.fAskBeforeKickingPassengersOut = TRUE;
	// It hangs over B14 with the merc aboard until the time is up.
	pVehicleList[helicopter].sSectorX = 14;
	GROUP& group = *GetGroup(pVehicleList[helicopter].ubMovementGroup);
	group.ubSectorX = group.ubNextX = 14;
	CHECK(BoardDedicatedCoopVehicle(id, static_cast<std::uint8_t>(helicopter)) == CoopVehicleRefusal::None, "aboard");
	fHelicopterIsAirBorne = TRUE; fHoveringHelicopter = TRUE;
	if (failures) return 1;
	CHECK(AskDedicatedCoopAboutPassengers() && Page()->question.kind == CoopVehicleQuestionKind::KickOutPassengers, "the players are asked");
	const auto first = DedicatedCoopVehicleQuestion().number;
	CHECK(first && !AnswerDedicatedCoopVehicleQuestion(first + 1, true) && merc.assignment().current() == VEHICLE, "only an answer to this question counts");
	CHECK(AnswerDedicatedCoopVehicleQuestion(first, true) && merc.assignment().current() != VEHICLE && fHeliReturnStraightToBase &&
		!DedicatedCoopVehicleQuestion().number, "yes: out they go, and he flies home");
	CHECK(!AnswerDedicatedCoopVehicleQuestion(first, true), "the second player's answer is too late");

	// Nobody answers: stock's "No" after five minutes of the campaign.
	fHeliReturnStraightToBase = FALSE; fHoveringHelicopter = TRUE; pVehicleList[helicopter].fBetweenSectors = FALSE;
	CHECK(AskDedicatedCoopAboutPassengers() && DedicatedCoopVehicleQuestion().number == first + 1, "asked again, with a new number");
	RestoreJa2CampaignClock((Minute + 4) * 60, (Minute + 4) * 60);
	ServeDedicatedCoopVehicles();
	CHECK(DedicatedCoopVehicleQuestion().number != 0, "there is time to think");
	RestoreJa2CampaignClock((Minute + 5) * 60, (Minute + 5) * 60);
	ServeDedicatedCoopVehicles();
	CHECK(!DedicatedCoopVehicleQuestion().number && fHeliReturnStraightToBase, "then he decides himself");

	// Too little fuel in the middle of a way: he can't wait there, so he turns round with everybody aboard.
	fHeliReturnStraightToBase = FALSE; fHoveringHelicopter = FALSE; pVehicleList[helicopter].fBetweenSectors = FALSE;
	CHECK(AskDedicatedCoopAboutPassengers() && !DedicatedCoopVehicleQuestion().number && fHeliReturnStraightToBase,
		"on the way he asks nobody and flies home at once");

	// Waldo's offer. A question that lost its point is taken away without stock's answer.
	fHelicopterIsAirBorne = FALSE; fHeliReturnStraightToBase = FALSE; gubHelicopterHitsTaken = 1;
	CHECK(AskDedicatedCoopAboutHelicopterRepair() && Page()->question.kind == CoopVehicleQuestionKind::WaldoRepair &&
		Page()->question.price == CalculateHelicopterRepairCost(CheckFact(FACT_HELI_DAMAGED_CAN_START_REPAIR, 0) != TRUE), "Waldo names his price");
	gubHelicopterHitsTaken = 0;
	ServeDedicatedCoopVehicles();
	CHECK(!DedicatedCoopVehicleQuestion().number && !gubHelicopterHoursToRepair, "nothing is broken any more");
	return 0;
}
}

int main(int argc, char** argv)
{
	const auto option = [=](const char* name) { return argc == 2 && std::strcmp(argv[1], name) == 0; };
	const bool flight = option("--flight"), debt = option("--debt"), questions = option("--questions"), sector = option("--sector"),
		shotDown = option("--shot-down"), exitMenu = option("--exit-menu");
	if (argc > 2 || (argc == 2 && !flight && !debt && !questions && !sector && !shotDown && !exitMenu)) return 2;
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261225) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "native fixture starts");
	CHECK(InitializeMemoryManager(), "native allocator starts");
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-coop-vehicles-fixture";
	profile->m_root = vfs::Path(NATIVE_COOP_TRAVEL_FIXTURE_ROOT); profile->m_writable = false;
	auto* location = new vfs_init::Location(); location->m_type = L"DIRECTORY";
	profile->addLocation(location, true); config.addProfile(profile, true);
	CHECK(vfs_init::initVirtualFileSystem(config, false), "test-owned Lua mounted without installed assets");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	fInMapMode = TRUE; gTacticalStatus.fDidGameJustStart = FALSE; gTacticalStatus.fEnemyInSector = FALSE;
	gbPlayerNum = OUR_TEAM; gfAtLeastOneMercWasHired = TRUE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{4};
	gGameOptions.fNewTraitSystem = FALSE; gGameExternalOptions.fDisease = FALSE; gGameOptions.ubSquadSize = 6;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 2; gGameExternalOptions.gfAllowReinforcements = FALSE;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0); RestoreJa2CampaignClock(Minute * 60, Minute * 60);
	SetJa2TacticalWorldSector(0, 0, -1); SetPendingNewScreen(NO_PENDING_SCREEN); gusSelectedSoldier = NOBODY;
	SetSelectedDestChar(-1); UnLockPauseState(); PauseGame(); SetEnemyEncounterCode(NO_ENCOUNTER_CODE);
	// The game's map array exists whether or not a sector is loaded.
	std::vector<MAP_ELEMENT> tiles(static_cast<std::size_t>(WORLD_MAX));
	gpWorldLevelData = tiles.data();
	for (int y = 1; y <= 16; ++y)
		for (int x = 1; x <= 16; ++x)
		{
			auto& sector = SectorInfo[SECTOR(x, y)];
			sector.ubGarrisonID = NO_GARRISON;
			for (auto& terrain : sector.ubTraversability) terrain = GROUNDBARRIER;
			if (y == 1) sector.ubTraversability[NORTH_STRATEGIC_MOVE] = EDGEOFWORLD;
			if (y == 16) sector.ubTraversability[SOUTH_STRATEGIC_MOVE] = EDGEOFWORLD;
			if (x == 1) sector.ubTraversability[WEST_STRATEGIC_MOVE] = EDGEOFWORLD;
			if (x == 16) sector.ubTraversability[EAST_STRATEGIC_MOVE] = EDGEOFWORLD;
			StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].bNameId = BLANK_SECTOR;
			StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].fEnemyControlled = FALSE;
		}
	SectorInfo[SECTOR(9, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = ROAD;
	SectorInfo[SECTOR(10, 1)].ubTraversability[WEST_STRATEGIC_MOVE] = ROAD;
	// Vehicles.xml, as far as these cases need it.
	gNewVehicle[HUMMER].iNewSeatingCapacities = 3; gNewVehicle[HUMMER].iNewMvtTypes = 1; gNewVehicle[HUMMER].VehicleSeats[0].fDriver = TRUE;
	gNewVehicle[HELICOPTER].iNewSeatingCapacities = 6; gNewVehicle[HELICOPTER].iNewMvtTypes = 4;
	// Stock's own progress needs the difficulty's data; its quotes are not the subject here.
	gfEditMode = TRUE;
	gGameExternalOptions.autoSaveOnAssertionFailure = FALSE;
	InitAllVehicles();
	InitSquads();
	uiExternalStaticNPCFaces.assign(2, 0);   // Skyrider's and Waldo's, made when a campaign starts
	const int result = flight ? Flight() : debt ? Debt() : questions ? Questions() : sector || exitMenu ? InSector(exitMenu) : shotDown ? ShotDown() : OnTheRoad();
	GetJa2CampaignEventQueue().clear();
	gpWorldLevelData = nullptr;
	if (!failures) std::printf("co-op vehicles passed\n");
	return result || failures ? 1 : 0;
}
