// The team's vehicles on the map of a co-op server: getting in, driving off with mercs of
// both players, Skyrider's flight, his bill, his questions, and a helicopter that is gone.
// Real vehicles, squads, groups and routes; no rule of the vehicles is replaced. Each case
// runs in its own process.
#include "DedicatedCoopVehicles.h"
#include "DedicatedCoopTravel.h"
#include "DedicatedServerOptions.h"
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
#include "PreBattle Interface.h"
#include "Quests.h"
#include "random.h"
#include "screenids.h"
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
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Vehicles.h"
#include "worlddef.h"
#include <Engine/Core/SimulationRandom.h>
#include <vfs/Core/vfs_init.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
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

int failures = 0, LastLine = 0;
void Check(int line, bool passed, const char* what)
{
	LastLine = line;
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
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}}, stale) == CoopVehicleRefusal::None && Page()->helicopter.way.empty(), "no way at all is told by his own sector");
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
	CHECK(FlyDedicatedCoopHelicopter({{13, 2}, {13, 3}}, stale) == CoopVehicleRefusal::Grounded &&
		BoardDedicatedCoopVehicle(id, static_cast<std::uint8_t>(helicopter)) == CoopVehicleRefusal::OutOfReach, "and takes no orders");
	return 0;
}

int Questions()
{
	auto& merc = Merc(0, FIRST_SQUAD, 14, 2);
	const auto id = GetJa2TacticalEntityId(merc);
	CHECK(!AskDedicatedCoopAboutPassengers() && !AskDedicatedCoopAboutHelicopterRepair(), "a single player gets stock's boxes");
	NoteDedicatedCoopExternalSpeech(SKYRIDER, 1);
	CHECK(DedicatedCoopVehicleSayings().empty() && !DedicatedCoopVehicleQuestion().number, "and nothing is written down");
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

	// Waldo's offer. A question that lost its point is taken away without stock's answer.
	fHelicopterIsAirBorne = FALSE; fHeliReturnStraightToBase = FALSE; gubHelicopterHitsTaken = 1;
	CHECK(AskDedicatedCoopAboutHelicopterRepair() && Page()->question.kind == CoopVehicleQuestionKind::WaldoRepair &&
		Page()->question.price == CalculateHelicopterRepairCost(CheckFact(FACT_HELI_DAMAGED_CAN_START_REPAIR, 0) != TRUE), "Waldo names his price");
	gubHelicopterHitsTaken = 0;
	ServeDedicatedCoopVehicles();
	CHECK(!DedicatedCoopVehicleQuestion().number && !gubHelicopterHoursToRepair, "nothing is broken any more");

	NoteDedicatedCoopExternalSpeech(SKYRIDER, 27);
	NoteDedicatedCoopExternalSpeech(WALDO, 22);
	const auto said = DedicatedCoopVehicleSayings();
	CHECK(said.size() == 2 && said[0].profile == SKYRIDER && said[0].quote == 27 && said[1].profile == WALDO && said[1].number == said[0].number + 1 &&
		said[0].name == gMercProfiles[SKYRIDER].zNickname && said[1].voice == gMercProfiles[WALDO].usVoiceIndex,
		"what they say is kept for the players");
	for (unsigned line = 0; line < 20; ++line) NoteDedicatedCoopExternalSpeech(SKYRIDER, line);
	CHECK(DedicatedCoopVehicleSayings().size() == CoopSession::MaximumCoopVehicleSayings &&
		CoopSession::ValidCoopVehicleSayings(DedicatedCoopVehicleSayings()), "a long talk keeps its newest lines");
	return 0;
}
}

// TEMPORARY: where it crashes on the build machine.
#ifdef __linux__
#include <csignal>
#include <dlfcn.h>
#include <execinfo.h>
#include <string>
#include <unistd.h>
static void Crashed(int)
{
	void* at[48];
	const int count = backtrace(at, 48);
	std::string command = "addr2line -f -C -p -e /proc/" + std::to_string(getpid()) + "/exe";
	for (int frame = 0; frame < count; ++frame)
	{
		Dl_info info{};
		if (!dladdr(at[frame], &info)) continue;
		char text[32];
		std::snprintf(text, sizeof(text), " %#zx", std::size_t(static_cast<char*>(at[frame]) - static_cast<char*>(info.dli_fbase)));
		command += text;
	}
	std::printf("CRASH after line %d\n", LastLine);
	(void)std::system(command.c_str());
	_exit(3);
}
static void WatchCrashes()
{
	static char stack[1 << 16];
	stack_t other{}; other.ss_sp = stack; other.ss_size = sizeof(stack);
	sigaltstack(&other, nullptr);
	struct sigaction action{}; action.sa_handler = Crashed; action.sa_flags = SA_ONSTACK;
	sigaction(SIGSEGV, &action, nullptr);
}
#else
static void WatchCrashes() {}
#endif

int main(int argc, char** argv)
{
	WatchCrashes();
	const auto option = [=](const char* name) { return argc == 2 && std::strcmp(argv[1], name) == 0; };
	const bool flight = option("--flight"), debt = option("--debt"), questions = option("--questions");
	if (argc > 2 || (argc == 2 && !flight && !debt && !questions)) return 2;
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
	InitAllVehicles();
	InitSquads();
	const int result = flight ? Flight() : debt ? Debt() : questions ? Questions() : OnTheRoad();
	GetJa2CampaignEventQueue().clear();
	gpWorldLevelData = nullptr;
	if (!failures) std::printf("co-op vehicles passed\n");
	return result || failures ? 1 : 0;
}
