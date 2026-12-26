// The shared book's chapter Routes on the real engine: stock's squads, movement groups
// and town militia, no command of a client and no installed campaign.
#include "DedicatedCoopRoutes.h"
#include "DedicatedCoopMapOrders.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "Game Clock.h"
#include "Strategic Movement.h"
#include "Strategic Path Types.h"
#include "StrategicGroupHost.h"
#include "StrategicSquadHost.h"
#include "Strategic Town Loyalty.h"
#include "Campaign Types.h"
#include "strategicmap.h"
#include "strategic.h"
#include "mapscreen.h"
#include "Town Militia.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "PreBattle Interface.h"
#include "Animation Data.h"
#include "Assignments.h"
#include "Squads.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Overhead.h"
#include "World Tile Map.h"
#include "worlddef.h"
#include "renderworld.h"
#include "screenids.h"
#include "gameloop.h"
#include "MemMan.h"
#include "random.h"
#include <Engine/Core/SimulationRandom.h>
#include <vfs/Core/vfs_init.h>
#include <cstdio>
#include <cstdlib>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }
extern BOOLEAN fInMapMode;
extern BOOLEAN gfStrategicMilitiaChangesMade;

using namespace CoopSession;
namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)

PeerIdentity Player(std::uint8_t number)
{
	PeerIdentity player{};
	player[0] = number;
	return player;
}

CoopBookView ViewOf(const PeerIdentity& player, const std::vector<CoopBookOwner>& owners)
{
	CoopBookView view;
	view.player = player; view.strategic = true; view.owners = owners;
	return view;
}

std::vector<std::uint8_t> PageOf(const CoopBookView& view, std::uint8_t number)
{
	CoopBookPublisher book;
	WriteDedicatedCoopRoutes(view, book);
	WriteDedicatedCoopTownsMilitia(view, book);
	std::vector<std::uint8_t> bytes;
	book.flush({}, 1, [&](const std::uint8_t* data, std::size_t size) {
		CoopBookPage page;
		if (DecodeCoopBookPage(data, size, page) && page.chapter == CoopBookChapter::Routes && page.number == number) bytes = page.bytes;
		return true;
	});
	return bytes;
}

CoopBookAnswer Send(const CoopBookView& view, const CoopRouteOrder& route)
{
	CoopBookWriter out;
	WriteCoopRouteOrder(route, out);
	CoopBookOrder order;
	order.kind = CoopRouteOrderKind; order.bytes = out.bytes();
	return RunDedicatedCoopRouteOrder(view, order);
}
CoopBookAnswer Send(const CoopBookView& view, const CoopSquadSplitOrder& split)
{
	CoopBookWriter out;
	WriteCoopSquadSplitOrder(split, out);
	CoopBookOrder order;
	order.kind = CoopSquadSplitOrderKind; order.bytes = out.bytes();
	return RunDedicatedCoopSquadSplitOrder(view, order);
}
CoopBookAnswer Send(const CoopBookView& view, const CoopTownMilitiaOrder& militia)
{
	CoopBookWriter out;
	WriteCoopTownMilitiaOrder(militia, out);
	CoopBookOrder order;
	order.kind = CoopTownMilitiaOrderKind; order.bytes = out.bytes();
	return RunDedicatedCoopTownMilitiaOrder(view, order);
}

TacticalActor& OnSquad(unsigned slot, INT8 squad)
{
	auto& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{static_cast<UINT16>(slot)}; actor.identity().incarnation() = 101 + slot;
	actor.identity().profile() = static_cast<UINT8>(21 + slot); actor.identity().bodyType() = REGMALE;
	actor.roster().active() = TRUE; actor.roster().team() = OUR_TEAM; actor.roster().inSector() = FALSE;
	actor.deployment().setSector(9, 1, 0); actor.deployment().groupId() = 0;
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.statistics().experienceLevel() = 6; actor.statistics().strength() = 100;
	actor.assignment().current() = actor.assignment().previous() = NO_ASSIGNMENT;
	CHECK(AdoptJa2TacticalEntity(actor), "merc adopted");
	CHECK(AddCharacterToSquad(&actor, squad) && actor.assignment().current() == squad, "merc joins a real squad");
	return actor;
}

StrategicGroupId GroupOf(const TacticalActor& actor) { return GetJa2StrategicGroupId(actor.deployment().groupId()); }

void SquadsAndRoutes()
{
	const PeerIdentity one = Player(1), two = Player(2);
	auto& barry = OnSquad(0, 0);
	auto& vicki = OnSquad(1, 0);
	auto& grizzly = OnSquad(2, 1);
	auto& igor = OnSquad(3, 1);
	const TacticalEntityId barryId = GetJa2TacticalEntityId(barry), vickiId = GetJa2TacticalEntityId(vicki),
		grizzlyId = GetJa2TacticalEntityId(grizzly), igorId = GetJa2TacticalEntityId(igor);
	if (failures) return;
	// Squad 1 is the first player's, squad 2 the other's; nobody owns the last merc.
	std::vector<CoopBookOwner> owners{{barryId, one}, {vickiId, one}, {grizzlyId, two}, {igorId, two}};
	const CoopBookView first = ViewOf(one, owners), second = ViewOf(two, owners);
	CoopRoutesOnMap map;
	CHECK(ReadCoopRoutes(PageOf(first, CoopRoutesPage), map) && map.squads.size() == 2 && map.mercs.size() == 4, "both squads are on the page");
	CHECK(map.squad(GroupOf(barry)) && map.squad(GroupOf(barry))->mayOrder && !map.squad(GroupOf(grizzly))->mayOrder &&
		map.merc(barryId)->mayTake && !map.merc(igorId)->mayTake && map.merc(barryId)->reason == CoopRouteMayTravel,
		"a player may send their own squad");
	CoopRouteOrder go;
	go.groups = {GroupOf(grizzly)}; go.from = {9, 1}; go.stops = {{10, 1}, {11, 1}};
	CoopBookAnswer answer = Send(first, go);
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && !igor.deployment().isBetweenSectors(), "not the other player's");
	// Without its player here the squad obeys whoever is.
	CHECK(ReadCoopRoutes(PageOf(ViewOf(one, {owners[0], owners[1]}), CoopRoutesPage), map) && map.squad(GroupOf(grizzly))->mayOrder &&
		map.merc(igorId)->mayTake, "a squad whose player is away obeys the one who is here");
	owners[3].player = one;
	const CoopBookView mixed = ViewOf(one, owners);
	CHECK(ReadCoopRoutes(PageOf(mixed, CoopRoutesPage), map) && map.squad(GroupOf(grizzly))->mayOrder && !map.merc(grizzlyId)->mayTake,
		"a squad with mercs of both obeys either, but nobody takes the other's mercs out of it");
	// Two squads at once, with a stop that is not next to the last one.
	go.groups = {GroupOf(barry), GroupOf(grizzly)}; go.stops = {{11, 1}};
	vicki.vitals().health() = OKLIFE - 1;
	answer = Send(mixed, go);
	CoopRouteRefusalSaid said;
	CHECK(answer.outcome == CoopBookOutcome::Refused && ReadCoopRouteRefusal(answer.detail, said) && said.sentence == 33 &&
		said.slot == vickiId.slot && !igor.deployment().isBetweenSectors() && !barry.deployment().isBetweenSectors(),
		"when one cannot, nobody leaves, and stock's sentence says who");
	vicki.vitals().health() = 100;
	go.from = {9, 2};
	CHECK(Send(mixed, go).outcome == CoopBookOutcome::Stale, "not a squad that is elsewhere by now");
	go.from = {9, 1};
	answer = Send(mixed, go);
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == CoopRouteSet && barry.deployment().isBetweenSectors() &&
		igor.deployment().isBetweenSectors(), "both leave");
	CHECK(ReadCoopRoutes(PageOf(mixed, CoopRoutesPage), map) && map.squad(GroupOf(barry)) && map.squad(GroupOf(barry))->onTheRoad &&
		map.squad(GroupOf(barry))->way.size() == 3 && map.squad(GroupOf(barry))->way[1].minutes == 89 &&
		map.squad(GroupOf(barry))->way[2].sector == CoopRouteSector{11, 1}, "the whole way is on the page");
	CHECK(Send(mixed, go).outcome == CoopBookOutcome::Stale, "an order for a squad that stood there");
	CoopSquadSplitOrder split;
	split.sector = {9, 1}; split.going = {barryId};
	answer = Send(mixed, split);
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && barry.assignment().current() == 0, "nobody leaves a squad on the road");
	for (const StrategicGroupId group : {GroupOf(barry), GroupOf(grizzly)})
	{
		// The fixture's script knows a second arrival only in A10.
		SectorInfo[SECTOR(9, 1)].fSurfaceWasEverPlayerControlled = FALSE;
		CoopRouteOrder end;
		end.groups = {group}; end.from = {9, 1}; end.onTheRoad = true;
		answer = Send(mixed, end);
		CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == CoopRouteEnded, "the route is ended");
	}
	CHECK(!barry.deployment().isBetweenSectors() && !igor.deployment().isBetweenSectors(), "in the same minute they stand there again");
	if (failures) return;

	// Stock stopped a squad on its way: it stands there with the rest of its route.
	GROUP* const stopped = ResolveJa2StrategicGroup(GroupOf(barry));
	auto* const waypoint = static_cast<WAYPOINT*>(MemAlloc(sizeof(WAYPOINT)));
	auto* const path = static_cast<PathSt*>(MemAlloc(sizeof(PathSt)));
	CHECK(stopped && !stopped->pWaypoints && waypoint && path, "a squad that stands");
	if (failures) return;
	*waypoint = {10, 1, nullptr};
	stopped->pWaypoints = waypoint;
	*path = {};
	path->uiSectorId = MAP_WORLD_X + 10;
	barry.strategicPath().adopt(path);
	CHECK(ReadCoopRoutes(PageOf(mixed, CoopRoutesPage), map) && !map.squad(GroupOf(barry))->onTheRoad &&
		map.squad(GroupOf(barry))->way.size() == 2, "the players see it");
	CoopRouteOrder none;
	none.groups = {GroupOf(barry)}; none.from = {9, 1};
	CHECK(Send(second, none).outcome == CoopBookOutcome::Refused && stopped->pWaypoints, "not the other player's to take away");
	answer = Send(mixed, none);
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == CoopRouteEnded && !stopped->pWaypoints &&
		barry.strategicPath().empty() && !barry.deployment().isBetweenSectors(), "the player can take it away");
	CHECK(ReadCoopRoutes(PageOf(mixed, CoopRoutesPage), map) && map.squad(GroupOf(barry))->way.size() == 1, "and nobody sees it any more");
	if (failures) return;

	// Barry goes alone: a squad of his own. Igor goes with him, Grizzly stays.
	split.going = {barryId, grizzlyId};
	answer = Send(mixed, split);
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && barry.assignment().current() == 0, "the other player's merc stays");
	split.going = {barryId, igorId};
	answer = Send(mixed, split);
	const INT8 gone = barry.assignment().current();
	CHECK(answer.outcome == CoopBookOutcome::Applied && gone > 1 && igor.assignment().current() == gone && vicki.assignment().current() == 0 &&
		grizzly.assignment().current() == 1 && NumberOfPeopleInSquad(gone) == 2, "whoever goes shares one new squad, the others stay");
	CHECK(GroupOf(barry) == GroupOf(igor) && GroupOf(barry) != GroupOf(vicki), "with a movement group of its own");
	// The whole new squad and Vicki, who joins it.
	split.squads = {static_cast<std::uint8_t>(gone)}; split.going = {barryId, igorId, vickiId};
	answer = Send(mixed, split);
	CHECK(answer.outcome == CoopBookOutcome::Applied && vicki.assignment().current() == gone && NumberOfPeopleInSquad(gone) == 3 &&
		SquadIsEmpty(0), "whoever joins a squad that goes needs no new one");
	// One of it stays behind: they go to a squad that stays, and Grizzly's has room.
	split.going = {barryId, vickiId};
	answer = Send(ViewOf(one, {}), split);
	CHECK(answer.outcome == CoopBookOutcome::Applied && igor.assignment().current() == 1 && barry.assignment().current() == gone, "whoever stays joins a squad that stays");
	split.going = {{barryId.slot, barryId.incarnation + 1}};
	CHECK(Send(mixed, split).outcome == CoopBookOutcome::Stale, "nobody of that name is here any more");
	CoopBookView away = mixed;
	away.strategic = false;
	CHECK(Send(away, split).outcome == CoopBookOutcome::NotNow && Send(away, go).outcome == CoopBookOutcome::NotNow, "not from a sector");
	CHECK(PageOf(away, CoopRoutesPage).empty() && PageOf(away, CoopTownMilitiaPage).empty(), "and no pages either");
}

// The same orders from the map one player opened over a loaded sector (DedicatedCoopMapOrders.h):
// squads elsewhere leave at once, nobody leaves a battle, and whoever stands in a won sector
// goes when the sector lets them, but never the last of them before it is put away.
void OverALoadedSector()
{
	auto& barry = *GetJa2SoldierRepository().resolve(0);
	auto& vicki = *GetJa2SoldierRepository().resolve(1);
	auto& igor = *GetJa2SoldierRepository().resolve(3);
	const TacticalEntityId barryId = GetJa2TacticalEntityId(barry);
	CHECK(barry.assignment().current() == vicki.assignment().current() && igor.assignment().current() == 1 &&
		!barry.deployment().isBetweenSectors() && !igor.deployment().isBetweenSectors(), "two squads stand in one sector");
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "a map");
	if (failures) return;
	InitRenderParams(0);
	gTacticalStatus.Team[MILITIA_TEAM].bFirstID = gTacticalStatus.Team[MILITIA_TEAM].bLastID = SoldierID{5};
	CoopBookView view = ViewOf(Player(1), {});
	view.strategic = false; view.tactical = true; view.worldGeneration = 5;
	CoopRouteOrder go;
	go.from = {9, 1}; go.stops = {{10, 1}, {11, 1}};
	{
		[[maybe_unused]] auto screen = OverrideCurrentScreen(GAME_SCREEN);
		NotifyJa2TacticalWorldLoaded(1);
		SetJa2TacticalWorldSector(5, 5, 0);
		CoopRoutesOnMap map;
		CHECK(ReadCoopRoutes(PageOf(view, CoopRoutesPage), map) && map.squads.size() == 2, "the map's page comes in a battle too");
		go.groups = {GroupOf(igor)};
		const CoopBookAnswer sent = Send(view, go);
		CHECK(sent.outcome == CoopBookOutcome::Applied && igor.deployment().isBetweenSectors() && !DedicatedCoopMapDepartureWaits(),
			"a squad elsewhere sets out during it");

		// Two of Drassen's sectors, neither of them loaded, then one that is.
		CoopTownMilitiaOrder militia;
		militia.town = 2;
		militia.rows = {{{13, 2}, {0, 0, 0}, {1, 0, 0}}, {{13, 3}, {3, 5, 1}, {2, 5, 1}}};
		gfStrategicMilitiaChangesMade = FALSE;
		CHECK(Send(view, militia).outcome == CoopBookOutcome::Applied && MilitiaInSectorOfRankStationary(13, 2, GREEN_MILITIA) == 1 &&
			!gfStrategicMilitiaChangesMade, "militia elsewhere are spread, and nothing is said to have changed on the field");
		SetJa2TacticalWorldSector(13, 2, 0);
		militia.rows = {{{13, 2}, {1, 0, 0}, {2, 0, 0}}, {{13, 3}, {2, 5, 1}, {1, 5, 1}}};
		const CoopBookAnswer held = Send(view, militia);
		CHECK(held.outcome == CoopBookOutcome::Refused && !held.text.empty() && MilitiaInSectorOfRankStationary(13, 2, GREEN_MILITIA) == 1,
			"but not into the battle");

		SetJa2TacticalWorldSector(9, 1, 0);
		INT32 tile = 12010;
		for (TacticalActor* const merc : {&barry, &vicki})
		{
			merc->roster().inSector() = TRUE; merc->roster().side() = gbPlayerNum;
			merc->position().gridNo() = tile++; merc->position().level() = 0;
		}
		go.groups = {GroupOf(barry)};
		CoopBookAnswer answer = Send(view, go);
		CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && !DedicatedCoopMapDepartureWaits(), "nobody walks out of a battle by the map");
		CoopSquadSplitOrder split;
		split.sector = {9, 1}; split.going = {barryId};
		CHECK(Send(view, split).outcome == CoopBookOutcome::Refused && GroupOf(barry) == GroupOf(vicki), "nor leaves the squad in it");

		view.securedSector = 4;
		answer = Send(view, go);
		CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == CoopRouteSet && DedicatedCoopMapDepartureWaits() &&
			barry.roster().inSector() && !barry.deployment().isBetweenSectors(), "out of a won one they go when it lets them");
		CHECK(Send(view, go).outcome == CoopBookOutcome::NotNow, "one way out at a time");
		CHECK(DedicatedCoopMapDepartureNeedsMap(), "nobody would hold the sector");
		CHECK(RunDedicatedCoopMapDeparture() != nullptr && !DedicatedCoopMapDepartureWaits() && barry.roster().inSector(),
			"so nobody leaves while it is loaded");

		answer = Send(view, split);
		CHECK(answer.outcome == CoopBookOutcome::Applied && GroupOf(barry) != GroupOf(vicki), "whoever goes alone gets a squad");
		if (failures) return;
		go.groups = {GroupOf(barry)};
		CHECK(Send(view, go).outcome == CoopBookOutcome::Applied && !DedicatedCoopMapDepartureNeedsMap(), "with somebody left the sector stays");
		CHECK(RunDedicatedCoopMapDeparture() == nullptr && !barry.roster().inSector() && barry.deployment().isBetweenSectors() &&
			vicki.roster().inSector() && !vicki.deployment().isBetweenSectors() && IsJa2TacticalWorldLoaded(), "and only the one goes");
		CHECK(RunDedicatedCoopMapDeparture() != nullptr, "nobody goes twice");

		go.groups = {GroupOf(vicki)};
		CHECK(Send(view, go).outcome == CoopBookOutcome::Applied && DedicatedCoopMapDepartureNeedsMap(), "the last one waits for the map");
		vicki.roster().inSector() = FALSE;
		NotifyJa2TacticalWorldUnloaded();
		SetJa2TacticalWorldSector(0, 0, -1);
	}
	CHECK(RunDedicatedCoopMapDeparture() == nullptr && vicki.deployment().isBetweenSectors(), "and sets out from there");
	CHECK(AcceptDedicatedCoopMapDeparture({GroupOf(vicki)}, {{12, 1, 0}}) && DedicatedCoopMapDepartureWaits(), "another one is accepted");
	DropDedicatedCoopMapDeparture();
	CHECK(!DedicatedCoopMapDepartureWaits(), "and forgotten with a sector that is contested again");
	ReleaseWorldTileMap();
}

void MilitiaOfATown()
{
	constexpr UINT8 Town = 2;
	const CoopRouteSector at[] = {{13, 2}, {13, 3}, {13, 4}};
	NUM_TOWNS = 13;
	for (unsigned i = 0; i < 3; ++i)
	{
		pTownNamesList[i] = Town;
		pTownLocationsList[i] = CALCULATE_STRATEGIC_INDEX(at[i].x, at[i].y);
		StrategicMap[CALCULATE_STRATEGIC_INDEX(at[i].x, at[i].y)].bNameId = Town;
		StrategicMap[CALCULATE_STRATEGIC_INDEX(at[i].x, at[i].y)].fEnemyControlled = FALSE;
	}
	pTownNamesList[3] = 0;
	gfHiddenTown[Town] = TRUE; gfMilitiaAllowedInTown[Town] = TRUE; sBaseSectorList[Town - 1] = 11;
	gGameExternalOptions.iMaxMilitiaPerSector = 20; gGameExternalOptions.iTrainingSquadSize = 10;
	gTownLoyalty[Town].fStarted = TRUE; gTownLoyalty[Town].ubRating = 50; gTownLoyalty[Town].sChange = 0; gubTownRebelSentiment[Town] = 20;
	const auto count = [&](unsigned i, UINT8 rank) { return MilitiaInSectorOfRankStationary(at[i].x, at[i].y, rank); };
	StrategicAddMilitiaToSector(13, 2, GREEN_MILITIA, 10); StrategicAddMilitiaToSector(13, 2, ELITE_MILITIA, 2);
	StrategicAddMilitiaToSector(13, 3, REGULAR_MILITIA, 5);
	const CoopBookView view = ViewOf(Player(1), {});
	CoopTownsMilitia towns;
	CHECK(ReadCoopTownsMilitia(PageOf(view, CoopTownMilitiaPage), towns) && towns.mostPerSector == 20 && towns.towns.size() == 1 &&
		towns.towns[0].town == Town && towns.towns[0].base == 11 && !towns.towns[0].fighting && towns.towns[0].sectors.size() == 3, "the town the team knows");
	if (failures) return;
	const auto& here = towns.towns[0].sectors;
	CHECK(here[0].sector == at[0] && here[0].count[0] == 10 && here[0].count[2] == 2 && here[1].count[1] == 5 && here[0].training &&
		here[0].peaceful && here[0].controlled && !here[0].onTheMove, "who stands where");
	CoopTownMilitiaOrder order;
	order.town = Town;
	order.rows = {{at[0], {10, 0, 2}, {4, 0, 1}}, {at[1], {0, 5, 0}, {3, 5, 1}}, {at[2], {0, 0, 0}, {3, 0, 0}}};
	CHECK(Send(view, order).outcome == CoopBookOutcome::Applied && count(0, 0) == 4 && count(1, 0) == 3 && count(2, 0) == 3 &&
		count(0, 2) == 1 && count(1, 2) == 1 && count(1, 1) == 5, "the militia are spread anew, and nobody is lost");
	CHECK(Send(view, order).outcome == CoopBookOutcome::Stale && count(0, 0) == 4, "not what the player saw any more");
	order.rows = {{at[0], {4, 0, 1}, {5, 0, 1}}, {at[2], {3, 0, 0}, {3, 0, 0}}};
	CHECK(Send(view, order).outcome == CoopBookOutcome::Invalid && count(0, 0) == 4, "nobody appears out of nowhere");
	order.rows = {{at[0], {4, 0, 1}, {0, 0, 0}}};
	CHECK(Send(view, order).outcome == CoopBookOutcome::Invalid && count(0, 0) == 4, "nobody goes without the player's yes");
	const int loyalty = gTownLoyalty[Town].ubRating * 1000 + gTownLoyalty[Town].sChange / 10;
	order.disband = true;
	CHECK(Send(view, order).outcome == CoopBookOutcome::Applied && !count(0, 0) && !count(0, 2) && count(1, 0) == 3, "with it they are sent home");
	CHECK(gTownLoyalty[Town].ubRating * 1000 + gTownLoyalty[Town].sChange / 10 < loyalty, "and the town minds");
	order.disband = false;
	StrategicAddMilitiaToSector(13, 4, GREEN_MILITIA, 17);
	order.rows = {{at[1], {3, 5, 1}, {2, 5, 1}}, {at[2], {20, 0, 0}, {21, 0, 0}}};
	CHECK(Send(view, order).outcome == CoopBookOutcome::Invalid && count(2, 0) == 20, "no sector holds more than stock lets it");
	StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 4)].fEnemyControlled = TRUE;
	order.rows = {{at[1], {3, 5, 1}, {4, 5, 1}}, {at[2], {20, 0, 0}, {19, 0, 0}}};
	CHECK(Send(view, order).outcome == CoopBookOutcome::Refused && count(2, 0) == 20, "not out of a sector the army holds");
	order.rows = {{{9, 1}, {0, 0, 0}, {0, 0, 0}}};
	CHECK(Send(view, order).outcome == CoopBookOutcome::Invalid, "not a sector of this town");
	order.town = Town + 1;
	CHECK(Send(view, order).outcome == CoopBookOutcome::Invalid, "not a town nobody knows yet");
}
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261225) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "native fixture starts");
	CHECK(InitializeMemoryManager(), "native allocator starts");
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-coop-routes-fixture";
	profile->m_root = vfs::Path(NATIVE_COOP_TRAVEL_FIXTURE_ROOT); profile->m_writable = false;
	auto* location = new vfs_init::Location(); location->m_type = L"DIRECTORY";
	profile->addLocation(location, true); config.addProfile(profile, true);
	CHECK(vfs_init::initVirtualFileSystem(config, false), "test-owned Lua mounted without installed assets");
	if (failures) return 1;
	GetJa2SoldierRepository().initializeSlots(); ResetJa2TacticalActorRosters();
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	fInMapMode = TRUE; gTacticalStatus.fDidGameJustStart = FALSE; gTacticalStatus.fEnemyInSector = FALSE;
	gbPlayerNum = OUR_TEAM; gfAtLeastOneMercWasHired = TRUE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{4};
	gGameOptions.fNewTraitSystem = FALSE; gGameExternalOptions.fDisease = FALSE; gGameOptions.ubSquadSize = 6;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 2; gGameExternalOptions.fIndividualMilitia = FALSE;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0); RestoreJa2CampaignClock(111600, 111600);
	SetJa2TacticalWorldSector(0, 0, -1); SetPendingNewScreen(NO_PENDING_SCREEN); gusSelectedSoldier = NOBODY;
	SetSelectedDestChar(-1); UnLockPauseState(); PauseGame();
	for (auto& sector : SectorInfo) for (auto& terrain : sector.ubTraversability) terrain = GROUNDBARRIER;
	SectorInfo[SECTOR(9, 1)].ubTraversability[1] = ROAD; SectorInfo[SECTOR(10, 1)].ubTraversability[3] = ROAD;
	SectorInfo[SECTOR(10, 1)].ubTraversability[1] = ROAD; SectorInfo[SECTOR(11, 1)].ubTraversability[3] = ROAD;
	InitSquads();
	MilitiaOfATown();
	SquadsAndRoutes();
	if (failures) return 1;
	OverALoadedSector();
	if (failures) return 1;
	std::printf("native coop routes: ok\n");
	return 0;
}
