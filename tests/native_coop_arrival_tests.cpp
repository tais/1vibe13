// Real native event arrivals with no renderer, dialogs, installed campaign or
// alternate movement/encounter rules. Each scenario has isolated process state.
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopMercOwners.h"
#include "DedicatedCoopTravel.h"
#include "GameContext.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "Game Clock.h"
#include "Game Events.h"
#include "Strategic Movement.h"
#include "Strategic Pathing.h"
#include "Strategic Path Types.h"
#include "StrategicGroupHost.h"
#include "Campaign Types.h"
#include "strategicmap.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface Bottom.h"
#include "PreBattle Interface.h"
#include "Assignments.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "strategic.h"
#include "Overhead.h"
#include "screenids.h"
#include "gameloop.h"
#include "Dialogue Control.h"
#include "random.h"
#include "LaptopSave.h"
#include "Auto Resolve.h"
#include "Strategic AI.h"
#include "Quests.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorQuoteFlags.h"
#include "Morale.h"
#include "TacticalDeployment.h"
#include "DedicatedCoopPlacement.h"
#include <Multiplayer/CoopPlacement.h>
#include <filesystem>
#include <fstream>
#include "Tactical Placement GUI.h"
#include "Soldier Add.h"
#include <Engine/Core/SimulationRandom.h>
#include <vfs/Core/vfs_init.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <utility>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }
extern BOOLEAN fInMapMode, gfProcessingGameEvents, gfWaitingForInput;
extern UINT32 guiGameSecondsPerRealSecond;
extern BOOLEAN HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote(GROUP*);
extern GARRISON_GROUP* gGarrisonGroup;
extern INT32 giGarrisonArraySize;
extern FLOAT gAmbushRadiusModifier;
extern void HandlePreBattleInterfaceStates();
extern UINT8 CalcTotalImportantSectors();
extern UINT16 TotalVisitableSurfaceSectors();
namespace
{
int failures = 0;
bool SamePreparation(const NativePreBattlePreparation& a, const NativePreBattlePreparation& b)
{
	return a.encounterCode == b.encounterCode && a.involvedMercs == b.involvedMercs &&
		a.uninvolvedMercs == b.uninvolvedMercs && a.ambushRadiusModifier == b.ambushRadiusModifier &&
		a.actions.autoResolve == b.actions.autoResolve && a.actions.enterSector == b.actions.enterSector &&
		a.actions.retreat == b.actions.retreat && a.actions.tacticalPlacement == b.actions.tacticalPlacement;
}
}
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

namespace
{
// Three ways in at every edge and one tile in the middle: all a placement asks of a map.
constexpr CoopSession::CoopPlacementWorld PlacementWorld{160, 160};
constexpr std::int32_t PlacementTile(std::int32_t column, std::int32_t row) { return row * 160 + column; }
constexpr std::int32_t PlacementEdges[4][3] = {
	{PlacementTile(41, 41), PlacementTile(45, 37), PlacementTile(37, 45)}, {PlacementTile(118, 41), PlacementTile(120, 43), PlacementTile(116, 39)},
	{PlacementTile(118, 118), PlacementTile(122, 114), PlacementTile(114, 122)}, {PlacementTile(41, 118), PlacementTile(43, 120), PlacementTile(39, 116)}};

void WritePlacementMap(const std::filesystem::path& file)
{
	std::vector<char> bytes;
	const auto put = [&](auto value) {
		const auto* const from = reinterpret_cast<const char*>(&value);
		bytes.insert(bytes.end(), from, from + sizeof(value));
	};
	put(5.0f); put(std::uint8_t{25});
	put(std::uint32_t{0x40}); put(std::int32_t{0}); put(std::uint32_t{2128}); // only entry points are saved
	bytes.resize(bytes.size() + 160 * 160 * (2 + 4 + 1)); // flat, empty, without rooms
	const std::size_t information = bytes.size();
	bytes.resize(information + 100);
	const auto entry = [&](std::size_t at, std::int32_t tile) {
		const auto narrow = static_cast<std::int16_t>(tile);
		std::memcpy(bytes.data() + information + at, &narrow, sizeof(narrow));
	};
	for (std::size_t side = 0; side < 4; ++side) entry(side * 2, PlacementEdges[side][0]);
	entry(12, PlacementTile(80, 80)); entry(14, -1);
	bytes[information + 9] = 25;
	for (std::size_t list = 0; list < 8; ++list)
	{
		put(static_cast<std::uint16_t>(list < 4 ? 3 : 0)); put(static_cast<std::uint16_t>(list < 4 ? 1 : 0));
		if (list < 4) for (const std::int32_t tile : PlacementEdges[list]) put(static_cast<std::uint16_t>(tile));
	}
	std::filesystem::create_directories(file.parent_path());
	std::ofstream to(file, std::ios::binary);
	to.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
	CHECK(to.good(), "the map for the placement is written");
}

// Stock's placement screen for two players, up to the moment the sector is entered.
void TestPlacement(std::uint64_t battle, bool ambush)
{
	using namespace CoopSession;
	using Order = CoopPlacementOrder;
	const PeerIdentity first{1}, second{2}, nobody{};
	std::vector<PeerIdentity> leaders{first, second};
	DedicatedCoopPlacementFrame frame;
	frame.nowMilliseconds = 5000; frame.players = {first, second}; frame.mayEnter = true;
	frame.leaders = [&](const std::vector<TacticalEntityId>& mercs) {
		CHECK(mercs.size() == 2, "both mercs are placed"); return leaders; };
	const auto run = [&](const PeerIdentity& player, Order order, std::size_t merc = 0, std::int32_t tile = 0) {
		CoopBookView view; view.player = player; view.strategic = true;
		CoopPlacementRequest request{battle, static_cast<std::uint16_t>(merc), static_cast<std::uint32_t>(101 + merc), tile};
		CoopBookWriter bytes;
		WriteCoopPlacementRequest(bytes, order, request);
		CoopBookOrder sent; sent.kind = CoopPlacementOrderKind(order); sent.bytes = bytes.bytes();
		return OrderDedicatedCoopPlacement(view, sent);
	};
	CoopPlacementSquad squad;
	CoopPlacementPlaces places;
	const auto look = [&](const PeerIdentity& player) {
		CoopBookView view; view.player = player;
		CoopBookPublisher book;
		WriteDedicatedCoopPlacement(view, book);
		squad = {}; places = {};
		std::size_t pages = 0;
		book.flush(TransportPeer{1}, 1, [&](const std::uint8_t* bytes, std::size_t size) {
			CoopBookPage page;
			if (!DecodeCoopBookPage(bytes, size, page) || page.bytes.empty()) return true;
			CoopBookReader from(page.bytes);
			pages += page.number == CoopPlacementSquadPage ? ReadCoopPlacementSquad(from, squad) : ReadCoopPlacementPlaces(from, places);
			return true;
		});
		return pages == 2 && CoopPlacementPlacesFit(squad, places);
	};
	ResetDedicatedCoopPlacement();
	CHECK(run(first, Order::Begin).outcome == CoopBookOutcome::Stale && !DedicatedCoopPlacementActive() && !look(first), "nothing to place yet");
	frame.battle = battle;
	CHECK(!UpdateDedicatedCoopPlacement(frame) && run(first, Order::Done).outcome == CoopBookOutcome::Stale, "no button without the screen");
	CHECK(run(first, Order::Begin).outcome == CoopBookOutcome::Applied && run(second, Order::Begin).outcome == CoopBookOutcome::Applied &&
		DedicatedCoopPlacementActive() && !UpdateDedicatedCoopPlacement(frame), "Go to Sector opens it once for both");
	if (!look(second)) { CHECK(false, "both players read the screen"); return; }
	CHECK(squad.map == "A10.DAT" && squad.x == 10 && squad.y == 1 && squad.mercs.size() == 2 && !squad.mercs[0].mine && squad.mercs[1].mine &&
		squad.mercs[1].incarnation == 102 && places.tiles == std::vector<std::int32_t>(2, NoCoopPlacement) && places.waiting && !places.done, "the second player's own merc is marked");
	CHECK((squad.center == PlacementTile(80, 80)) == ambush && (squad.mercs[0].side == (ambush ? CoopPlacementSide::Center : CoopPlacementSide::West)),
		"from the west, or in the middle of an ambush");
	const auto& points = PlacementEdges[3];
	const std::int32_t good = ambush ? PlacementTile(84, 80) : PlacementTile(42, 118), wrong = ambush ? PlacementTile(95, 80) : PlacementTile(118, 118);
	CHECK(run(second, Order::Place, 0, good).outcome == CoopBookOutcome::Refused, "nobody places the other player's merc");
	CHECK(run(first, Order::Place, 0, wrong).detail == 1 && run(first, Order::Done).outcome == CoopBookOutcome::Refused, "a wrong place, and nobody may stay behind");
	CHECK(run(first, Order::Place, 0, good).outcome == CoopBookOutcome::Applied && run(second, Order::PlaceGroup, 1, good).outcome == CoopBookOutcome::Applied && look(first),
		"each places their own");
	CHECK(ambush ? places.tiles == std::vector<std::int32_t>(2, good) : places.tiles[0] == points[0] && places.tiles[1] == points[1],
		"at the nearest way in where nobody stands");
	CHECK(run(first, Order::Clear).outcome == CoopBookOutcome::Applied && look(first) && places.tiles[0] == NoCoopPlacement && places.tiles[1] != NoCoopPlacement,
		"Clear takes only my own up");
	CHECK(run(first, Order::Spread).outcome == CoopBookOutcome::Applied && look(first) && CoopPlacementAllowed(PlacementWorld, squad, squad.mercs[0].side, places.tiles[0]) &&
		(ambush || places.tiles[0] != places.tiles[1]), "Spread finds them a place");
	CHECK(run(first, Order::Done).outcome == CoopBookOutcome::Applied && !UpdateDedicatedCoopPlacement(frame) && look(first) && places.done && places.waiting &&
		places.seconds == 120, "the battle waits for the other player");
	// A lost connection: the screen comes back as it was.
	frame.players = {first}; frame.nowMilliseconds += 60000;
	CHECK(!UpdateDedicatedCoopPlacement(frame) && look(second) && !places.done && places.seconds == 60, "whoever comes back has the rest of the time");
	leaders = {first, first};
	CHECK(UpdateDedicatedCoopPlacement(frame) == battle, "a merc lent to me counts as mine: all ready");
	EndDedicatedCoopPlacement(false);
	CHECK(!DedicatedCoopPlacementActive() && !look(first), "a sector that could not be entered closes the screen");

	leaders = {first, second}; frame.players = {first, second};
	CHECK(!UpdateDedicatedCoopPlacement(frame) && run(second, Order::Begin).outcome == CoopBookOutcome::Applied && !UpdateDedicatedCoopPlacement(frame) &&
		run(second, Order::Spread).outcome == CoopBookOutcome::Applied && run(second, Order::Done).outcome == CoopBookOutcome::Applied &&
		!UpdateDedicatedCoopPlacement(frame), "again, and the first player does nothing");
	CHECK(run(second, Order::Place, 1, good).outcome == CoopBookOutcome::Applied && look(second) && !places.done, "a merc moved again takes the Done back");
	CHECK(run(second, Order::Done).outcome == CoopBookOutcome::Applied, "done again");
	frame.players.clear(); frame.nowMilliseconds += 500000;
	CHECK(!UpdateDedicatedCoopPlacement(frame) && !UpdateDedicatedCoopPlacement(frame), "nobody is here: no battle");
	frame.players = {first, second};
	CHECK(!UpdateDedicatedCoopPlacement(frame), "the time runs again from the return");
	frame.nowMilliseconds += 119999;
	CHECK(!UpdateDedicatedCoopPlacement(frame), "not a moment too early");
	frame.nowMilliseconds += 1; frame.mayEnter = false;
	CHECK(!UpdateDedicatedCoopPlacement(frame), "not over a scene");
	frame.mayEnter = true;
	CHECK(UpdateDedicatedCoopPlacement(frame) == battle, "then the battle begins with who is placed");
	EndDedicatedCoopPlacement(true);
	leaders = {nobody, nobody};
	CHECK(!UpdateDedicatedCoopPlacement(frame) && run(first, Order::Begin).outcome == CoopBookOutcome::Applied && !UpdateDedicatedCoopPlacement(frame) &&
		run(first, Order::Done).outcome == CoopBookOutcome::Refused, "without a merc there is nothing to press");
	frame.battle = 0;
	CHECK(!UpdateDedicatedCoopPlacement(frame) && !DedicatedCoopPlacementActive(), "a battle that was settled closes the screen");
	ResetDedicatedCoopPlacement();
}
}

int main(int argc, char** argv)
{
	using Kind = DedicatedCoopArrivalKind;
	using Reply = DedicatedCoopArrivalReply;
	using Result = DedicatedCoopArrivalReplyResult;
	using Enter = DedicatedCoopArrivalEnterResult;
	using Retreat = DedicatedCoopArrivalRetreatResult;
	using Deploy = NativePreBattleDeployment;
	// "--saved" after a scenario: the server stops with the decision pending, and
	// the scenario's checks run on the decision a resumed server took over.
	const bool saved = argc == 3 && std::strcmp(argv[2], "--saved") == 0;
	const auto option = [=](const char* arg) { return (argc == 2 || saved) && std::strcmp(argv[1], arg) == 0; };
	const bool ambush = option("--ambush"), deployment = option("--deployment"), scout = option("--scout");
	const bool retreated = option("--retreat"), concealed = option("--concealed"), reinforcements = option("--reinforcements");
	const bool randomFailure = option("--prepare-failure");
	const bool retreatAction = option("--retreat-action");
	const bool retreatWarningFailure = option("--retreat-warning-failure");
	const bool retreatFailure = option("--retreat-failure") || retreatWarningFailure;
	const bool battle = option("--battle") || ambush || deployment || scout || retreated || concealed || reinforcements || randomFailure || retreatAction || retreatFailure;
	const bool together = option("--coordinate-together"), alone = option("--coordinate-alone");
	const bool onward = option("--coordinate-onward"), three = option("--coordinate-three");
	const bool coordinate = option("--coordinate") || together || alone || onward || three;
	const bool nonfinal = option("--nonfinal");
	const bool stale = option("--stale");
	const bool capacity = option("--capacity");
	const bool multiple = option("--multiple");
	const bool invalid = option("--invalid");
	const bool bloodcats = option("--bloodcats");
	const bool hostile = battle || coordinate || bloodcats;
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20260907) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "native fixture starts");
	if (failures) return 1;
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-coop-arrival-fixture";
	profile->m_root = vfs::Path(NATIVE_COOP_TRAVEL_FIXTURE_ROOT); profile->m_writable = false;
	auto* location = new vfs_init::Location(); location->m_type = L"DIRECTORY";
	profile->addLocation(location, true); config.addProfile(profile, true);
	const bool placement = !saved && (option("--battle") || deployment);
	const std::filesystem::path maps = std::filesystem::temp_directory_path() / (deployment ? "ja2-coop-placement-ambush" : "ja2-coop-placement");
	if (placement)
	{
		WritePlacementMap(maps / "MAPS" / "A10.DAT");
		auto* own = new vfs_init::Profile();
		own->m_name = L"placement-map"; own->m_root = vfs::Path(maps.string().c_str()); own->m_writable = false;
		auto* folder = new vfs_init::Location(); folder->m_type = L"DIRECTORY";
		own->addLocation(folder, true); config.addProfile(own, true);
	}
	CHECK(vfs_init::initVirtualFileSystem(config, false), "test-owned native campaign Lua mounted");
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	fInMapMode = TRUE; gTacticalStatus.fDidGameJustStart = FALSE; gTacticalStatus.fEnemyInSector = FALSE;
	gbPlayerNum = OUR_TEAM; gfAtLeastOneMercWasHired = TRUE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	gGameOptions.fNewTraitSystem = FALSE; gGameExternalOptions.fDisease = FALSE; gGameExternalOptions.iStrengthToLiftHalfKilo = 2;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0); RestoreJa2CampaignClock(111600, 111600);
	SetSelectedDestChar(-1); UnLockPauseState(); PauseGame();
	GROUP group{}, later{}; PLAYERGROUP members[2]{}; ENEMYGROUP enemies{};
	GARRISON_GROUP garrison{}; garrison.ubComposition = QUEEN_DEFENCE;
	gGarrisonGroup = &garrison; giGarrisonArraySize = 1;
	group.ubGroupID = 20; group.usGroupTeam = OUR_TEAM; group.ubGroupSize = 2;
	group.ubSectorX = 9; group.ubSectorY = 1; group.ubTransportationMask = FOOT;
	CHECK(gpGroupList == nullptr, "isolated group fixture"); gpGroupList = &group;
	CHECK(AdoptJa2StrategicGroup(group), "native group adopted");
	const auto identity = GetJa2StrategicGroupId(20);
	for (unsigned i = 0; i < 2; ++i)
	{
		auto& actor = *repository.resolve(i);
		actor.identity().id() = SoldierID{static_cast<UINT16>(i)}; actor.identity().incarnation() = 101 + i;
		actor.identity().profile() = NO_PROFILE; actor.roster().active() = TRUE; actor.roster().team() = OUR_TEAM;
		if (hostile) actor.identity().profile() = 21 + i;
		actor.statistics().experienceLevel() = 6; actor.statistics().leadership() = deployment ? 95 : 20;
		actor.deployment().groupId() = 20; actor.deployment().setSector(9, 1, 0); actor.assignment().current() = 0;
		actor.vitals().health() = actor.vitals().maximumHealth() = 100;
		actor.vitals().breath() = actor.vitals().maximumBreath() = 100; actor.statistics().strength() = 100;
		CHECK(AdoptJa2TacticalEntity(actor), "native actor adopted"); members[i].actor = GetJa2TacticalEntityId(actor);
	}
	members[0].next = &members[1]; group.pPlayerList = &members[0];
	for (auto& sector : SectorInfo) for (auto& terrain : sector.ubTraversability) terrain = GROUNDBARRIER;
	SectorInfo[SECTOR(9, 1)].ubTraversability[1] = ROAD; SectorInfo[SECTOR(10, 1)].ubTraversability[3] = ROAD;
	SectorInfo[SECTOR(10, 1)].ubTraversability[1] = ROAD; SectorInfo[SECTOR(11, 1)].ubTraversability[3] = ROAD;
	// Scout morale refreshes native campaign progress. Supply the difficulty and
	// sector data normally loaded from XML: x86 traps on missing divisors while
	// ARM can silently produce zero. Keep the real morale/progress path active.
	gGameOptions.ubDifficultyLevel = DIF_LEVEL_EASY;
	zDiffSetting[DIF_LEVEL_EASY].iNumKillsPerProgressPoint = 10;
	NUMBER_OF_SAMS = 1; gpSamSectorX[0] = 2; gpSamSectorY[0] = 4;
	SectorInfo[SECTOR(2, 4)].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD;
	for (INT16 x = 9; x <= 11; ++x)
		SectorInfo[SECTOR(x, 1)].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD;
	CHECK(zDiffSetting[gGameOptions.ubDifficultyLevel].iNumKillsPerProgressPoint > 0,
		"native campaign progress has a kills divisor");
	CHECK(CalcTotalImportantSectors() > 0, "native campaign progress has an important sector");
	CHECK(TotalVisitableSurfaceSectors() > 0, "native campaign progress has visitable surface sectors");
	if (failures) return 1;
	auto& npc = gMercProfiles[191]; npc.Type = PROFILETYPE_NPC; npc.bLife = 100;
	npc.sSectorX = 10; npc.sSectorY = 1; npc.bSectorZ = 0;
	if (battle || coordinate) SectorInfo[SECTOR(10, 1)].ubNumTroops = 1;
	if (bloodcats)
	{
		gBloodcatPlacements[SECTOR(10, 1)][0].PlacementType = BLOODCAT_PLACEMENT_LAIR;
		SectorInfo[SECTOR(10, 1)].bBloodCats = SectorInfo[SECTOR(10, 1)].bBloodCatPlacements = 2;
	}
	DedicatedCoopArrivalState state, other;
	CoopSession::CoopCampaignArrival observation;
	using ObservationStage = CoopSession::CoopCampaignArrivalStage;
	CHECK(state.captureObservation(observation) && !observation.decision, "new runtime observes an explicit empty arrival queue");
	CHECK(!DedicatedCoopArrivalDecisionPending() && !DeferDedicatedCoopArrival(Kind::WildernessNpc, &group), "unbound legacy UI is not intercepted");
	if (battle)
	{
		// 7.3: a save knows whose merc is whose, by the native team's profiles.
		const CoopSession::PeerIdentity anna{{1}}, bert{{2}};
		CoopSession::CoopActorOwnershipLedger evening, next;
		std::optional<DedicatedCoopMercOwnerSaveState> owners, without;
		CHECK(CaptureDedicatedCoopMercOwners(owners) && !owners, "a campaign without co-op players saves no owners");
		BindDedicatedCoopMercOwners(&evening);
		CHECK(CaptureDedicatedCoopMercOwners(owners) && !owners, "nor one in which nobody was dealt a merc yet");
		CHECK(evening.restoreOwner(members[0].actor, bert) && evening.restoreOwner(members[1].actor, anna), "two mercs, two players");
		CHECK(CaptureDedicatedCoopMercOwners(owners) && owners && owners->players.size() == 2 && owners->mercs.size() == 2 &&
			owners->mercs[0].profile == 21 && owners->players[owners->mercs[0].player] == bert &&
			owners->mercs[1].profile == 22 && owners->players[owners->mercs[1].player] == anna, "the save names both");
		repository.resolve(1)->status().flags() |= SOLDIER_VEHICLE;
		CHECK(CaptureDedicatedCoopMercOwners(without) && without && without->mercs.size() == 1 && without->mercs[0].profile == 21,
			"a vehicle belongs to nobody");
		repository.resolve(1)->status().flags() &= ~SOLDIER_VEHICLE;
		BindDedicatedCoopMercOwners(nullptr);
		StageDedicatedCoopMercOwners(std::optional<DedicatedCoopMercOwnerSaveState>(owners));
		BindDedicatedCoopMercOwners(&next);
		CHECK(next.ownerOf(members[0].actor) && *next.ownerOf(members[0].actor) == bert &&
			next.ownerOf(members[1].actor) && *next.ownerOf(members[1].actor) == anna && next.seatedCount() == 2,
			"a resumed campaign has them back before anybody is dealt a merc");
		CoopSession::CoopActorOwnershipLedger later;
		BindDedicatedCoopMercOwners(&later);
		CHECK(later.ownerCount() == 0 && later.seatedCount() == 0, "one load gives them back once");
		BindDedicatedCoopMercOwners(nullptr);
	}
	CHECK(BindDedicatedCoopArrivalState(state) && !BindDedicatedCoopArrivalState(other), "exclusive runtime binding cannot be stolen");
	UnbindDedicatedCoopArrivalState(other);
	CHECK(ReplyToDedicatedCoopArrival(1, Reply::Acknowledge) == Result::NotPending, "empty replies do nothing");
	CHECK(RetreatFromDedicatedCoopArrivalBattle(1) == Retreat::NotPending, "empty retreat cannot mutate a campaign");
	CHECK(EnterDedicatedCoopArrivalBattle(1, Deploy::Spread) == Enter::NotPending &&
		!ApplyHeadlessPreBattleDeployment() && !SpreadHeadlessPreBattleMercs(), "entry/deployment cannot run without an explicit prepared battle");
	// The hook belongs after the native predicate. No notice for another sector,
	// a dead/recruited/already-spoken-to NPC, or a marked town.
	CHECK(!HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote(&group) && !state.size(), "NPC in another sector does not cause a notice");
	npc.sSectorX = 9;
	for (unsigned rule = 0; rule < 4; ++rule)
	{
		if (rule == 0) npc.bLife = 0;
		if (rule == 1) npc.ubMiscFlags = PROFILE_MISC_FLAG_RECRUITED;
		if (rule == 2) npc.ubLastDateSpokenTo = 1;
		if (rule == 3) StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].bNameId = 1;
		CHECK(!HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote(&group) && !state.size(), "native NPC exclusions cannot be bypassed by headless capture");
		npc.bLife = 100; npc.ubMiscFlags = 0; npc.ubLastDateSpokenTo = 0;
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].bNameId = BLANK_SECTOR;
	}
	npc.sSectorX = 10;
	const auto start = StartDedicatedCoopTravel(identity, onward ? 11 : 10, 1);
	CHECK(start.code == DedicatedCoopTravelStartCode::Started, "native adjacent leg starts");
	if (coordinate)
	{
		// A native militia reinforcement is still en route to the same sector.
		later.ubGroupID = 21; later.usGroupTeam = MILITIA_TEAM; later.ubGroupSize = 1;
		later.ubSectorX = 11; later.ubSectorY = 1; later.ubNextX = 10; later.ubNextY = 1;
		later.fBetweenSectors = TRUE; later.uiTraverseTime = 89; later.uiArrivalTime = start.arrivalMinutes + 10;
		group.next = &later; CHECK(AdoptJa2StrategicGroup(later), "reinforcement group adopted");
	}
	if (retreated) group.uiFlags |= GROUPFLAG_JUST_RETREATED_FROM_BATTLE;
	if (ambush || deployment || scout)
	{
		SectorInfo[SECTOR(10, 1)].ubNumTroops = 0; SectorInfo[SECTOR(10, 1)].ubGarrisonID = NO_GARRISON;
		later.ubGroupID = 21; later.usGroupTeam = ENEMY_TEAM; later.ubGroupSize = 7;
		later.ubSectorX = 10; later.ubSectorY = 1; enemies.ubNumTroops = 7;
		later.pEnemyGroup = &enemies; group.next = &later;
		CHECK(AdoptJa2StrategicGroup(later), "native mobile enemy group adopted");
		gfAutoAmbush = TRUE;
		if (scout)
		{
			gGameOptions.fNewTraitSystem = TRUE; gSkillTraitValues.ubMaxNumberOfTraits = 3;
			gSkillTraitValues.ubNumberOfMajorTraitsAllowed = 2; gSkillTraitValues.fSCPreventsTheEnemyToAmbushMercs = TRUE;
			repository.resolve(0)->statistics().skillTrait(0) = SCOUTING_NT;
			gMercProfiles[21].bCharacterTrait = gMercProfiles[22].bCharacterTrait = CHAR_TRAIT_COWARD;
			gMoraleSettings.bValues[MORALE_ENEMYGROUP_COWARD] = -7;
			gMoraleSettings.bModifiers[MORALE_MOD_MAX] = 50;
		}
	}
	auto& queue = GetJa2CampaignEventQueue();
	const auto finishFixture = [&]() {
		UnbindDedicatedCoopArrivalState(state);
		CHECK(!DedicatedCoopArrivalDecisionPending() && !IsHeadlessPreBattleActive(), "composition teardown unbinds only its own state and logical battle");
		RemovePGroupWaypoints(&group);
		for (unsigned i = 0; i < 2; ++i) repository.resolve(i)->strategicPath().reset();
		gpGroupList = nullptr; ResetJa2StrategicGroupDirectory(); queue.clear();
		gGarrisonGroup = nullptr; giGarrisonArraySize = 0;
		return failures ? 1 : 0;
	};
	const auto stopAndResume = [&]() {
		const auto rng = GetGameSimulationRandomSource()->checkpoint();
		CoopSession::CoopCampaignArrival before, after;
		const bool prepared = state.preparedBattle() != nullptr;
		const auto report = prepared ? *state.preparedBattle() : NativePreBattlePreparation{};
		const auto old = state.front()->id;
		CHECK(state.captureObservation(before) && DedicatedCoopArrivalsSavable(), "a pending decision can be saved");
		std::optional<DedicatedCoopArrivalSaveState> captured;
		std::vector<std::uint8_t> bytes, again;
		DedicatedCoopArrivalSaveState loaded;
		CHECK(CaptureDedicatedCoopArrivals(captured) && captured && captured->prepared == prepared &&
			captured->decisions.size() == state.size() && EncodeDedicatedCoopArrivalSaveState(*captured, bytes) &&
			DecodeDedicatedCoopArrivalSaveState(bytes, loaded) && EncodeDedicatedCoopArrivalSaveState(loaded, again) && again == bytes,
			"the decisions survive their own bytes");
		if (failures) return;
		// A save that could not be matched on resume is refused instead.
		const auto seconds = GetWorldTotalSeconds();
		RestoreJa2CampaignClock(seconds + 1, seconds + 1);
		CHECK(!CaptureDedicatedCoopArrivals(captured) && !captured, "no save of a decision from another moment");
		RestoreJa2CampaignClock(seconds, seconds);
		group.fBetweenSectors = TRUE;
		CHECK(!CaptureDedicatedCoopArrivals(captured) && !captured, "no save of a decision whose squad is on the road");
		group.fBetweenSectors = FALSE;
		// Damaged or unknown bytes never become a decision.
		for (unsigned fault = 0; fault < 8; ++fault)
		{
			auto damaged = bytes;
			if (fault == 0) damaged.pop_back();
			if (fault == 1) damaged.resize(bytes.size() + 4);
			if (fault == 2) damaged[0] = 2;                    // version
			if (fault == 3) damaged[4] = damaged[5] = 0;       // no decision
			if (fault == 4) damaged[48] = 4;                   // kind
			if (fault == 5) damaged[49] = 0;                   // no group
			if (fault == 6) damaged[52] = 17;                  // column
			if (fault == 7) damaged[12] ^= 8;                  // prepared or not
			DedicatedCoopArrivalSaveState untouched; untouched.encounterCode = 77;
			CHECK(!DecodeDedicatedCoopArrivalSaveState(damaged, untouched) && untouched.encounterCode == 77 && untouched.decisions.empty(),
				"damaged decisions are refused whole");
		}
		const auto stop = [&]() {
			// The process ends. Stock's save keeps these and nothing else here.
			const auto persistent = gfPersistantPBI, locator = gfBlitBattleSectorLocator, cantRetreat = gfCantRetreatInPBI;
			const auto x = gubPBSectorX, y = gubPBSectorY, z = gubPBSectorZ, code = GetEnemyEncounterCode();
			UnbindDedicatedCoopArrivalState(state); state.reset();
			gfPersistantPBI = persistent; gfBlitBattleSectorLocator = locator; gfCantRetreatInPBI = cantRetreat;
			gubPBSectorX = x; gubPBSectorY = y; gubPBSectorZ = z; SetEnemyEncounterCode(code);
			gfHighPotentialForAmbush = !gfHighPotentialForAmbush; gfAutoAmbush = !gfAutoAmbush;
			gAmbushRadiusModifier = 1.0f;
			CHECK(!DedicatedCoopArrivalDecisionPending() && !IsHeadlessPreBattleActive() && !ResolvePreBattleGroup(), "nothing of the old process is left");
		};
		const auto high = gfHighPotentialForAmbush, automatic = gfAutoAmbush;
		stop();
		// A campaign that is not the one that was saved fails by name.
		StageDedicatedCoopArrivals(loaded);
		group.ubSectorX = 11;
		CHECK(BindDedicatedCoopArrivalState(state) && state.failure() && !state.preparedBattle() && !IsHeadlessPreBattleActive(),
			"decisions that do not fit the campaign are refused, not guessed");
		group.ubSectorX = 10;
		UnbindDedicatedCoopArrivalState(state); state.reset();
		if (prepared)
		{
			StageDedicatedCoopArrivals(loaded);
			repository.resolve(1)->roster().active() = FALSE;
			CHECK(BindDedicatedCoopArrivalState(state) && state.failure() && !state.preparedBattle() && !IsHeadlessPreBattleActive(),
				"a prepared battle with other mercs is refused");
			repository.resolve(1)->roster().active() = TRUE;
			UnbindDedicatedCoopArrivalState(state); state.reset();
		}
		// And the campaign that was: exactly the decisions as they stood, once.
		UnPauseGame();
		StageDedicatedCoopArrivals(std::move(loaded));
		CHECK(BindDedicatedCoopArrivalState(state) && !state.failure() && state.front() && state.front()->id > old &&
			state.captureObservation(after), "the resumed server takes the decisions over");
		if (!state.front()) return;
		before.decision = after.decision;
		CHECK(CoopSession::SameCoopCampaignArrival(before, after) && GamePaused() && !AllowedToTimeCompress(),
			"the players see the same decision, and time still waits for it");
		CHECK((state.preparedBattle() != nullptr) == prepared && IsHeadlessPreBattleActive() == prepared &&
			(!prepared || (SamePreparation(*state.preparedBattle(), report) && ResolvePreBattleGroup() == &group &&
				gAmbushRadiusModifier == report.ambushRadiusModifier)), "a prepared battle stays prepared");
		CHECK(gfHighPotentialForAmbush == high && gfAutoAmbush == automatic && GetGameSimulationRandomSource()->checkpoint() == rng,
			"the encounter's context is back, without a single die rolled");
		CHECK(BindDedicatedCoopArrivalState(state) && state.size() == before.pendingCount, "the saved decisions are taken over once");
	};
	if (together || alone)
	{
		// Two squads of mercs on the way to the same enemy sector, ten minutes
		// apart: stock's "coordinate a simultaneous arrival?" (wall 2).
		using Answer = DedicatedCoopArrivalCoordinationResult;
		using ArrivalKind = CoopSession::CoopCampaignArrivalKind;
		// After YES the wait is longer than stock's 30-minute warning.
		const UINT32 first = start.arrivalMinutes, last = first + (together ? 45 : 10);
		auto& merc = *repository.resolve(0); auto& other = *repository.resolve(1);
		group.ubGroupSize = 1; members[0].next = nullptr;
		later.usGroupTeam = OUR_TEAM; later.ubTransportationMask = FOOT; later.pPlayerList = &members[1];
		other.deployment().groupId() = 21; other.deployment().setSector(11, 1, 0); other.deployment().beginStrategicTransit();
		other.assignment().current() = 1; other.strategicPath().reset();
		later.uiArrivalTime = last;
		CHECK(queue.schedule({last * 60, 21, 0, ONETIME_EVENT, EVENT_GROUP_ARRIVAL, 0}).event, "the second squad's arrival is due");
		const auto arrivals = [&](std::uint32_t slot, UINT32 minute) {
			unsigned all = 0, exact = 0;
			for (const auto* event = queue.head(); event; event = event->next)
				if (event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == slot) { ++all; exact += event->scheduledSeconds == minute * 60; }
			return all == 1 && exact == 1;
		};
		auto& clock = game.runtime().campaignClockScheduler();
		const auto runUntilAsked = [&]() {
			CHECK(TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_60MINS), "the time leader can run time");
			for (unsigned frame = 0; frame < 600 && !state.size() && !state.failure(); ++frame) (void)AdvanceClockFromFixedStep(clock, 10000);
			CHECK(!state.failure() && state.size() == 1, "exactly one decision waits");
		};
		runUntilAsked();
		if (failures || !state.front()) return 1;
		if (saved) stopAndResume();
		if (!state.front()) return 1;
		const auto question = *state.front();
		CHECK(question.kind == Kind::CoordinateAttack && question.group == identity && GetWorldTotalMin() == first && GamePaused() &&
			!group.fBetweenSectors && group.ubSectorX == 10 && later.fBetweenSectors, "stock asks when the first squad arrives");
		CHECK(state.captureObservation(observation) && observation.kind == ArrivalKind::CoordinateAttack &&
			observation.stage == ObservationStage::Pending && !observation.severalSquads && !observation.encounterCode, "one other squad, and enemies");
		const auto rng = GetGameSimulationRandomSource()->checkpoint();
		for (unsigned fault = 0; fault < 6; ++fault)
		{
			if (fault == 0) gfProcessingGameEvents = TRUE;
			if (fault == 1) SetPendingNewScreen(MSG_BOX_SCREEN);
			if (fault == 2) RestoreJa2CampaignClock(question.worldSeconds + 1, question.worldSeconds + 1);
			if (fault == 3) SetEnemyEncounterCode(ENTERING_BLOODCAT_LAIR_CODE);
			if (fault == 4) group.ubSectorX = 11;
			if (fault == 5) later.next = &group;
			for (const bool answer : {true, false})
				CHECK(AnswerDedicatedCoopArrivalCoordination(question.id, answer) != Answer::Applied && state.size() == 1 && !state.failure() &&
					!group.fBetweenSectors && arrivals(21, last) && GetGameSimulationRandomSource()->checkpoint() == rng,
					"a changed context refuses both answers and changes nothing");
			gfProcessingGameEvents = FALSE; SetPendingNewScreen(NO_PENDING_SCREEN);
			RestoreJa2CampaignClock(question.worldSeconds, question.worldSeconds);
			SetEnemyEncounterCode(NO_ENCOUNTER_CODE); group.ubSectorX = 10; later.next = nullptr;
		}
		CHECK(AnswerDedicatedCoopArrivalCoordination(question.id + 1, together) == Answer::StaleDecision && state.size() == 1, "another decision's answer is stale");
		CHECK(AnswerDedicatedCoopArrivalCoordination(question.id, together) == Answer::Applied, "the players' answer is taken");
		CHECK(AnswerDedicatedCoopArrivalCoordination(question.id, together) == (together ? Answer::NotPending : Answer::StaleDecision), "and only once");
		CHECK(GamePaused() && GetWorldTotalMin() == first && !gfWaitingForInput && !PauseStateLocked() && !gfPreBattleInterfaceActive &&
			arrivals(21, last) && later.fBetweenSectors && later.uiArrivalTime == last, "time stays paused and the second squad keeps coming");
		if (together)
		{
			CHECK(!state.size() && state.captureObservation(observation) && !observation.decision, "the question is gone");
			CHECK(group.fBetweenSectors && group.ubSectorX == 9 && group.ubSectorY == 1 && group.ubNextX == 10 && group.ubNextY == 1 &&
				group.uiArrivalTime == last && !group.uiTraverseTime && arrivals(20, last), "the first squad waits on the road for the second's minute");
			CHECK(merc.deployment().isBetweenSectors() && merc.deployment().sectorX() == 9 && merc.deployment().sectorY() == 1,
				"its merc travels with it");
			const auto strength = merc.statistics().strength();
			runUntilAsked();
			if (failures || !state.front()) return 1;
			CHECK(state.front()->kind == Kind::Battle && GetWorldTotalMin() == last && state.front()->id > question.id, "both arrive at once, with no second question");
			CHECK(!group.fBetweenSectors && !later.fBetweenSectors && group.ubSectorX == 10 && later.ubSectorX == 10 &&
				!merc.deployment().isBetweenSectors() && !other.deployment().isBetweenSectors() && merc.deployment().sectorX() == 10 &&
				other.deployment().sectorX() == 10 && !queue.head(), "both squads and their mercs stand in the sector");
			CHECK(merc.statistics().strength() == strength, "waiting trains nobody");
		}
		else
		{
			CHECK(state.size() == 1 && state.front()->id > question.id && state.front()->kind == Kind::Battle && state.front()->group == identity &&
				state.front()->dialogGroup == identity && !group.fBetweenSectors && group.ubSectorX == 10, "NO starts the first squad's own battle");
			// Militia next door: stock's NO does not ask about them.
			gGameExternalOptions.gfAllowReinforcements = TRUE;
			SectorInfo[SECTOR(9, 1)].ubNumberOfCivsAtLevel[0] = 3;
		}
		NativePreBattlePreparation report;
		CHECK(PrepareDedicatedCoopArrivalBattle(state.front()->id, report) == DedicatedCoopArrivalPrepareResult::Prepared &&
			report.involvedMercs == (together ? 2u : 1u) && report.uninvolvedMercs == (together ? 0u : 1u) && report.actions.enterSector,
			"the battle has both squads after YES and only the first after NO");
		CHECK(AnswerDedicatedCoopArrivalCoordination(state.front()->id, true) == Answer::UnsupportedDecision, "a battle takes no such answer");
		// Stock's plural text and its bloodcats.
		CHECK(DeferDedicatedCoopArrival(Kind::CoordinateAttack, &group, nullptr, 2) && state.size() == 2, "a later question queues behind the battle");
		state.reset();
		// New mercs who landed among the enemy: the last of the flight asks for the battle.
		{
			CampaignAimArrivalResult landed;
			landed.error = CampaignAimArrivalError::None; landed.group = identity; landed.landingX = 10; landed.landingY = 1;
			const auto flight = [&](std::uint32_t merc) { return queue.schedule({GetWorldTotalSeconds(), merc, 0, ONETIME_EVENT, EVENT_DELAYED_HIRING_OF_MERC, 0}).event; };
			auto* const executing = flight(5);
			auto* const next = flight(6);
			CHECK(executing && next, "two mercs land in the same minute");
			DeferDedicatedCoopLandingBattle({executing->id, {}}, landed);
			CHECK(!state.size(), "the battle waits for the rest of the flight");
			CHECK(queue.erase(next) == CampaignEventQueueError::None, "the second merc has landed too");
			landed.landingX = 11;
			DeferDedicatedCoopLandingBattle({executing->id, {}}, landed);
			CHECK(!state.size(), "a landing without enemies starts no battle");
			landed.landingX = 10;
			DeferDedicatedCoopLandingBattle({executing->id, {}}, landed);
			CHECK(state.size() == 1 && state.front()->kind == Kind::Battle && state.front()->group == identity &&
				state.front()->dialogGroup == identity,
				"the last landing among the enemy asks the players for the battle");
			CHECK(queue.erase(executing) == CampaignEventQueueError::None, "the dispatcher retires the landing");
			state.reset();
		}
		SetEnemyEncounterCode(ENTERING_BLOODCAT_LAIR_CODE);
		CHECK(DeferDedicatedCoopArrival(Kind::CoordinateAttack, &group, nullptr, 2) && state.captureObservation(observation) &&
			observation.severalSquads && observation.encounterCode == CoopSession::CoopCampaignBloodcatLairCode, "several squads and bloodcats reach the clients");
		// Nobody is on the way any more: waiting for them is refused, fighting is not.
		if (together)
			CHECK(AnswerDedicatedCoopArrivalCoordination(state.front()->id, true) == Answer::GroupChanged && state.size() == 1 && !state.failure() &&
				AnswerDedicatedCoopArrivalCoordination(state.front()->id, false) == Answer::Applied && state.front()->kind == Kind::Battle,
				"YES needs somebody to wait for");
		return finishFixture();
	}
	if (onward || three)
	{
		// onward: the first squad's route goes on past the enemy sector, and the
		// enemies are gone before the shared minute. three: the second squad
		// reaches the sector in the first one's minute, a third one later.
		using Answer = DedicatedCoopArrivalCoordinationResult;
		const UINT32 first = start.arrivalMinutes, last = first + 10;
		auto& merc = *repository.resolve(0); auto& other = *repository.resolve(1);
		GROUP third{}; PLAYERGROUP thirdMember{};
		group.ubGroupSize = 1; members[0].next = nullptr;
		other.strategicPath().reset(); other.assignment().current() = 1;
		const auto road = [&](GROUP& squad, PLAYERGROUP& member, TacticalActor& actor, UINT32 minute) {
			squad.usGroupTeam = OUR_TEAM; squad.ubTransportationMask = FOOT; squad.ubGroupSize = 1; squad.pPlayerList = &member;
			squad.ubSectorX = 11; squad.ubSectorY = 1; squad.ubNextX = 10; squad.ubNextY = 1;
			squad.fBetweenSectors = TRUE; squad.uiTraverseTime = 89; squad.uiArrivalTime = minute;
			actor.deployment().groupId() = squad.ubGroupID; actor.deployment().setSector(11, 1, 0); actor.deployment().beginStrategicTransit();
			CHECK(queue.schedule({minute * 60, squad.ubGroupID, 0, ONETIME_EVENT, EVENT_GROUP_ARRIVAL, 0}).event, "a squad's arrival is due");
		};
		road(later, members[1], other, three ? first : last);
		if (three)
		{
			auto& late = *repository.resolve(2);
			late.identity().id() = SoldierID{2}; late.identity().incarnation() = 103; late.identity().profile() = 23;
			late.roster().active() = TRUE; late.roster().team() = OUR_TEAM; late.assignment().current() = 2;
			late.vitals().health() = late.vitals().maximumHealth() = 100; late.vitals().breath() = late.vitals().maximumBreath() = 100;
			late.statistics().strength() = 100; late.statistics().experienceLevel() = 6;
			CHECK(AdoptJa2TacticalEntity(late), "the third squad's merc adopted");
			gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{2};
			third.ubGroupID = 22; thirdMember.actor = GetJa2TacticalEntityId(late); later.next = &third;
			CHECK(AdoptJa2StrategicGroup(third), "the third squad adopted");
			road(third, thirdMember, late, last);
		}
		auto& clock = game.runtime().campaignClockScheduler();
		const auto run = [&](auto&& done) {
			// An arrival stops fast time, as in stock: the time leader runs it again.
			for (unsigned frame = 0; frame < 600 && !state.size() && !state.failure() && !done(); ++frame)
			{
				if (!IsTimeBeingCompressed()) CHECK(TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_60MINS), "the time leader can run time");
				(void)AdvanceClockFromFixedStep(clock, 10000);
			}
			CHECK(!state.failure(), "no arrival failed");
		};
		run([] { return false; });
		if (failures || !state.front()) return 1;
		CHECK(state.size() == 1 && state.front()->kind == Kind::CoordinateAttack && GetWorldTotalMin() == first, "stock asks one question");
		CHECK(AnswerDedicatedCoopArrivalCoordination(state.front()->id, true) == Answer::Applied && !state.size() &&
			group.fBetweenSectors && group.ubSectorX == 9 && group.uiArrivalTime == last, "the asking squad waits on the road");
		if (onward)
		{
			CHECK(merc.strategicPath().head() && merc.strategicPath().head()->uiSectorId == UINT32(CALCULATE_STRATEGIC_INDEX(9, 1)),
				"its route starts again from the sector it waits in");
			SectorInfo[SECTOR(10, 1)].ubNumTroops = 0; npc.bLife = 0;
			run([&] { return group.ubSectorX == 11 && !group.fBetweenSectors; });
			CHECK(!state.size() && group.ubSectorX == 11 && !group.fBetweenSectors && merc.deployment().sectorX() == 11, "with the enemies gone the squad goes on to the end of its route");
			CHECK(merc.strategicPath().empty() && !group.pWaypoints && later.ubSectorX == 10 && !later.fBetweenSectors, "no route is left behind");
			PauseGame();
			CHECK(StartDedicatedCoopTravel(identity, 10, 1).code == DedicatedCoopTravelStartCode::Started, "and the squad takes its next order");
		}
		else
		{
			// Stock moves only the asking squad back: one that came in with it stays.
			CHECK(!later.fBetweenSectors && later.ubSectorX == 10 && third.uiArrivalTime == last, "the squad that came in the same minute stays in the sector");
			run([] { return false; });
			if (failures || !state.front()) return 1;
			NativePreBattlePreparation report;
			CHECK(state.size() == 1 && state.front()->kind == Kind::Battle && GetWorldTotalMin() == last && !group.fBetweenSectors && !third.fBetweenSectors,
				"one battle starts at the shared minute");
			CHECK(PrepareDedicatedCoopArrivalBattle(state.front()->id, report) == DedicatedCoopArrivalPrepareResult::Prepared &&
				report.involvedMercs == 3 && !report.uninvolvedMercs, "all three squads fight in it");
			CHECK(report.actions.retreat && RetreatFromDedicatedCoopArrivalBattle(state.front()->id) == Retreat::Retreated && !state.size(), "they can retreat together");
			CHECK(group.fBetweenSectors && group.ubNextX == 9 && later.fBetweenSectors && later.ubNextX == 11 && third.fBetweenSectors && third.ubNextX == 11,
				"each squad goes back the way it came");
		}
		return finishFixture();
	}
	const auto sentinel = queue.schedule({start.arrivalMinutes * 60 + 1, 27, 0, ONETIME_EVENT, EVENT_GROUP_ABOUT_TO_ARRIVE, 0});
	const auto volunteers = LaptopSaveInfo.dMilitiaVolunteerPool;
	CHECK(TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_60MINS), "native strategic time starts");
	auto& scheduler = game.runtime().campaignClockScheduler();
	for (unsigned frame = 0; frame < 300 && group.fBetweenSectors; ++frame)
		(void)AdvanceClockFromFixedStep(scheduler, 10000);
	CHECK(!group.fBetweenSectors && group.ubSectorX == 10 && !group.pWaypoints &&
		!repository.resolve(0)->deployment().isBetweenSectors() && !repository.resolve(1)->deployment().isBetweenSectors(), "native callback completed the arrival before asking");
	CHECK(!state.failure() && state.size() == 1 && state.front(), "native rule records one pending decision, not a local dialog");
	if (!state.front()) return 1;
	if (saved) stopAndResume();
	if (!state.front()) return 1;
	auto pending = *state.front();
	CHECK(state.captureObservation(observation) && observation.decision == pending.id && observation.pendingCount == 1 &&
		observation.x == 10 && observation.y == 1 && observation.stage == ObservationStage::Pending && !observation.nativeEnterSector &&
		!observation.involvedMercs && observation.finalDestination == pending.finalDestination,
		"real native arrival publishes its exact notice without preparing a battle or granting commands");
	CHECK(pending.group == identity && pending.x == 10 && pending.y == 1 && pending.z == 0 && pending.worldSeconds == start.arrivalMinutes * 60 &&
		pending.kind == (coordinate ? Kind::CoordinateAttack : hostile ? Kind::Battle : Kind::WildernessNpc), "typed decision identifies exact native context");
	CHECK(pending.finalDestination == !hostile, "only NPC decisions query friendly route completion");
	if (bloodcats) CHECK(pending.encounterCode == BLOODCAT_AMBUSH_CODE && SectorInfo[SECTOR(10, 1)].bBloodCats == 2,
		"native bloodcat ambush detection and population survive without the notification dialog");
	CHECK(GamePaused() && !IsTimeBeingCompressed() && gfTimeInterrupt && GetWorldTotalSeconds() == pending.worldSeconds &&
		queue.validate() && queue.size() == 1 && queue.head() == sentinel.event, "arrival interrupts at the exact timestamp, retaining the next stable event");
	CHECK(!IsJa2TacticalWorldLoaded() && !gfPreBattleInterfaceActive && !fDisableMapInterfaceDueToBattle &&
		DialogueQueueIsEmpty() && !DialogueActive() && !PauseStateLocked(), "no world load, GUI/dialogue continuation or stolen pause lock");
	CHECK(LaptopSaveInfo.dMilitiaVolunteerPool == volunteers + (hostile ? 0 : 7), "peaceful NPC arrival still executes native Lua; hostile arrival does not liberate the sector");
	CHECK(!AllowedToTimeCompress() && !TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_60MINS), "pending decision rejects time-leader resume");
	CHECK(StartDedicatedCoopTravel(identity, 11, 1).code != DedicatedCoopTravelStartCode::Started && !group.pWaypoints, "new travel cannot bypass the decision");
	const auto rng = GetGameSimulationRandomSource()->checkpoint();
	const auto notice = observation;
	for (unsigned read = 0; read < 100; ++read)
		CHECK(state.captureObservation(observation) && CoopSession::SameCoopCampaignArrival(notice, observation) &&
			GetGameSimulationRandomSource()->checkpoint() == rng && queue.head() == sentinel.event && GetWorldTotalSeconds() == pending.worldSeconds,
			"observation cannot roll RNG, advance events, choose an action or traverse native mutable state");
	for (unsigned frame = 0; frame < 100; ++frame) (void)AdvanceClockFromFixedStep(scheduler, 10000);
	CHECK(GetWorldTotalSeconds() == pending.worldSeconds && queue.head() == sentinel.event && GetGameSimulationRandomSource()->checkpoint() == rng, "idle frames cannot advance events or RNG");
	// Even a legacy caller restoring clock scalars cannot bypass the decision at
	// the actual scheduler boundary. Restore them through native pause afterward.
	UnPauseGame(); guiGameSecondsPerRealSecond = 3600; SetClockResolutionPerSecond(60);
	CHECK(AdvanceClockFromFixedStep(scheduler, 1000000).error == CampaignClockScheduleError::Inactive &&
		GetWorldTotalSeconds() == pending.worldSeconds && queue.head() == sentinel.event, "scheduler independently blocks pending decisions");
	guiGameSecondsPerRealSecond = 0; SetClockResolutionPerSecond(0); PauseGame();
	CHECK(ReplyToDedicatedCoopArrival(pending.id + 1, Reply::Stop) == Result::StaleDecision && state.size() == 1, "wrong ID cannot consume a decision");
	CHECK(DeferDedicatedCoopArrival(pending.kind, &group, hostile && !coordinate ? &group : nullptr) && state.size() == 1, "identical native notice is coalesced without a new ID");
	if (hostile)
	{
		CHECK(EnterDedicatedCoopArrivalBattle(pending.id, Deploy::Spread) == (coordinate ? Enter::UnsupportedDecision : Enter::NotPrepared),
			"entry cannot implicitly prepare/reroll or answer another native interaction");
		CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == (coordinate ? Retreat::UnsupportedDecision : Retreat::NotPrepared),
			"retreat cannot prepare or answer another native interaction");
		if (!coordinate)
			CHECK(AnswerDedicatedCoopArrivalCoordination(pending.id, true) == DedicatedCoopArrivalCoordinationResult::UnsupportedDecision &&
				AnswerDedicatedCoopArrivalCoordination(pending.id, false) == DedicatedCoopArrivalCoordinationResult::UnsupportedDecision && state.size() == 1,
				"a battle is not the coordination question");
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::UnsupportedDecision &&
			ReplyToDedicatedCoopArrival(pending.id, Reply::Stop) == Result::UnsupportedDecision && state.size() == 1,
			"battle/coordination stays pending, never treated as an NPC acknowledgment or automatic result");
		if (coordinate) CHECK(!gfWaitingForInput && (later.uiFlags & GROUPFLAG_SIMULTANEOUSARRIVAL_CHECKED) &&
			later.uiArrivalTime == start.arrivalMinutes + 10 && later.fBetweenSectors, "native coordination detection retained; no forced synchronized arrival");
		using Prepared = DedicatedCoopArrivalPrepareResult;
		NativePreBattlePreparation report; report.encounterCode = 244;
		const auto untouched = report;
		CHECK(PrepareDedicatedCoopArrivalBattle(pending.id + 1, report) == Prepared::StaleDecision && SamePreparation(report, untouched),
			"stale preparation cannot change native state or output");
		if (coordinate)
			CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::UnsupportedDecision && !IsHeadlessPreBattleActive(),
				"coordination is not silently answered by battle preparation");
		else
		{
			auto& actor = *repository.resolve(0);
			actor.assignment().fallAsleep();
			if (concealed) actor.featureFlags().secondaryFlags() |= SOLDIER_CONCEALINSERTION;
			const auto beforePrepare = GetGameSimulationRandomSource()->checkpoint();
			for (unsigned fault = 0; fault < 7; ++fault)
			{
				if (fault == 0) gfProcessingGameEvents = TRUE;
				if (fault == 1) SetPendingNewScreen(MSG_BOX_SCREEN);
				if (fault == 2) gfTacticalTraversal = TRUE;
				if (fault == 3) gfPreBattleInterfaceActive = TRUE;
				if (fault == 4) RestoreJa2CampaignClock(pending.worldSeconds + 1, pending.worldSeconds + 1);
				if (fault == 5) group.ubSectorX = 11;
				if (fault == 6) group.next = &group;
				CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) != Prepared::Prepared && SamePreparation(report, untouched) &&
					!state.preparedBattle() && !IsHeadlessPreBattleActive() && actor.assignment().isAsleep() &&
					GetGameSimulationRandomSource()->checkpoint() == beforePrepare,
					"invalid preparation is side-effect-free before native wake/RNG/publication");
				// The first two pass by themselves, and the battle is asked about again.
				CHECK(state.captureObservation(observation) && !observation.nativeEnterSector &&
					observation.stage == (fault < 2 ? ObservationStage::Pending : ObservationStage::Unsupported),
					"a refused preparation is not presented as a battle still loading, a notice in the way is");
				CHECK(DedicatedCoopArrivalsSavable() == (fault < 2),
					"a battle co-op cannot offer is not saved: the save before it is the way out");
				gfProcessingGameEvents = FALSE; group.next = (ambush || deployment || scout) ? &later : nullptr;
				gfTacticalTraversal = FALSE; gfPreBattleInterfaceActive = FALSE;
				RestoreJa2CampaignClock(pending.worldSeconds, pending.worldSeconds); group.ubSectorX = 10;
				SetPendingNewScreen(NO_PENDING_SCREEN);
			}
			if (reinforcements)
			{
				gGameExternalOptions.gfAllowReinforcements = TRUE;
				SectorInfo[SECTOR(9, 1)].ubNumberOfCivsAtLevel[0] = 3;
				gTacticalStatus.uiFlags |= WANT_MILITIA_REINFORCEMENTS;
				CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::ReinforcementDecisionRequired &&
					SamePreparation(report, untouched) && !IsHeadlessPreBattleActive() && actor.assignment().isAsleep() &&
					GetGameSimulationRandomSource()->checkpoint() == beforePrepare && (gTacticalStatus.uiFlags & WANT_MILITIA_REINFORCEMENTS),
					"native adjacent militia question remains unanswered, without clearing flags or preparing battle");
				CHECK(state.captureObservation(observation) && observation.stage == ObservationStage::ReinforcementsRequired &&
					!observation.involvedMercs && !observation.nativeEnterSector, "clients can distinguish the unsatisfied native reinforcement question");
				CHECK(DedicatedCoopArrivalsSavable(), "the reinforcement question can wait for the next evening");
				// Remove the fixture reinforcements, not a player answer. The same
				// native preflight can now progress because no question is required.
				SectorInfo[SECTOR(9, 1)].ubNumberOfCivsAtLevel[0] = 0;
			}
			CHECK(pending.justRetreated == retreated && !(group.uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE),
				"native arrival flag cleanup cannot lose the deferred retreat restriction");
			if (randomFailure)
			{
				auto exhausted = GetGameSimulationRandomSource()->checkpoint();
				exhausted.rawValuesGenerated = UINT64_MAX;
				CHECK(GetGameSimulationRandomSource()->restoreCheckpoint(exhausted) == SimulationRandomCheckpointError::None,
					"native RNG exhaustion injected without a production test hook");
				CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::Failed && state.failure() &&
					!state.preparedBattle() && IsHeadlessPreBattleActive() && SamePreparation(report, untouched) &&
					!GetGameSimulationRandomSource()->healthy(), "failure after native preparation begins latches without publishing a partially prepared result");
				CHECK(state.captureObservation(observation) && observation.stage == ObservationStage::Failed &&
					!observation.nativeEnterSector && !observation.involvedMercs, "failed native preparation cannot advertise partial battle choices");
				for (unsigned retry = 0; retry < 100; ++retry)
					CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::Failed && SamePreparation(report, untouched),
						"partial native failure cannot be retried or acknowledged away");
				CHECK(GamePaused() && !AllowedToTimeCompress() && queue.head() == sentinel.event &&
					GetGameSimulationRandomSource()->checkpoint() == exhausted, "failed preparation retains native pause/event/RNG boundary");
			}
			else
			{
				// Left over from a battle that is over: no sector is loaded.
				SectorInfo[SECTOR(10, 1)].ubTroopsInBattle = 1;
				CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::Prepared && state.preparedBattle() &&
					IsHeadlessPreBattleActive() && !actor.assignment().isAsleep(), "one native preparation wakes mercs without screen widgets");
				CHECK(!SectorInfo[SECTOR(10, 1)].ubTroopsInBattle, "nobody counts as in a battle that is not there");
				if (!state.preparedBattle()) return 1;
				if (saved)
				{
					stopAndResume();
					if (!state.preparedBattle()) return 1;
					pending = *state.front();
				}
				CHECK(state.captureObservation(observation) && observation.stage == ObservationStage::Prepared &&
					observation.encounterCode == report.encounterCode && observation.involvedMercs == report.involvedMercs &&
					observation.uninvolvedMercs == report.uninvolvedMercs && observation.nativeAutoResolve == report.actions.autoResolve &&
					observation.nativeEnterSector == report.actions.enterSector && observation.nativeRetreat == report.actions.retreat &&
					observation.nativePlacement == report.actions.tacticalPlacement,
					"prepared observation is the cached native result, including ambush/scout/deployment restrictions");
				const auto encounter = bloodcats ? BLOODCAT_AMBUSH_CODE : ambush ? ENEMY_AMBUSH_CODE :
					deployment ? ENEMY_AMBUSH_DEPLOYMENT_CODE : concealed ? CONCEALINSERTION_CODE : scout ? ENEMY_ENCOUNTER_CODE : ENTERING_ENEMY_SECTOR_CODE;
				CHECK(report.encounterCode == encounter && report.involvedMercs == 2 && report.uninvolvedMercs == 0 && report.ambushRadiusModifier > 0 &&
					report.actions.enterSector && report.actions.autoResolve == scout && report.actions.retreat == !(ambush || deployment || bloodcats || concealed || retreated) &&
					report.actions.tacticalPlacement == !(ambush || bloodcats || concealed), "native encounter, ambush, scout, deployment and retreat permissions preserved");
				INT16 x = 0, y = 0, z = -1;
				CHECK(GetCurrentBattleSectorXYZ(&x, &y, &z) && x == 10 && y == 1 && z == 0 &&
					GetCurrentBattleSectorXYZAndReturnTRUEIfThereIsABattle(&x, &y, &z) &&
					PlayerMercInvolvedInThisCombat(&actor) && ResolvePreBattleGroup() == &group,
					"native participants see the logical battle without pretending a PBI screen exists");
				if (placement)
				{
					const auto dice = GetGameSimulationRandomSource()->checkpoint();
					const auto radius = std::exchange(gGameExternalOptions.usAmbushSpreadRadiusMercs, UINT16{10});
					TestPlacement(pending.id, deployment);
					gGameExternalOptions.usAmbushSpreadRadiusMercs = radius;
					std::error_code ignored;
					std::filesystem::remove_all(maps, ignored);
					CHECK(GetGameSimulationRandomSource()->checkpoint() == dice && state.preparedBattle() && IsHeadlessPreBattleActive(),
						"placing changes nothing before the sector is entered");
				}
				CHECK(!gfPreBattleInterfaceActive && !IsJa2TacticalWorldLoaded() && !fDisableMapInterfaceDueToBattle &&
					DialogueQueueIsEmpty() && !DialogueActive() && !PauseStateLocked() && GamePaused() && state.size() == 1 &&
					!AllowedToTimeCompress() && queue.head() == sentinel.event && GetWorldTotalSeconds() == pending.worldSeconds,
					"preparation does not choose enter/retreat/autoresolve, open GUI/dialogue, consume pending event or resume time");
				CHECK(bloodcats || CheckFact(FACT_FIRST_BATTLE_BEING_FOUGHT, 0), "native first-battle fact prepared");
				if (reinforcements) CHECK(!(gTacticalStatus.uiFlags & WANT_MILITIA_REINFORCEMENTS), "native no-reinforcements path clears prior flag after successful preflight");
				const auto records = gMercProfiles[actor.identity().profile()].records.usAmbushesExperienced;
				CHECK(records == ((ambush || deployment || bloodcats || scout) ? 1 : 0), "native ambush/scout records applied once");
				const auto morale = actor.morale().tacticalModifier();
				if (scout) CHECK(morale == -7, "native coward morale rule runs once before the scout prevents the ambush");
				if (scout) CHECK(repository.resolve(1)->dialogue().hasSaid(SOLDIER_QUOTE_SAID_LOW_MORAL) && DialogueQueueIsEmpty(),
					"awake low-morale merc keeps native quote bookkeeping without queuing a headless GUI continuation");
				const auto preparedRng = GetGameSimulationRandomSource()->checkpoint();
				if (!report.actions.retreat)
					CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::NotPermitted &&
						GetGameSimulationRandomSource()->checkpoint() == preparedRng && !group.fBetweenSectors && state.size() == 1,
						"native ambush/bloodcat/concealed/just-retreated restrictions cannot be bypassed");
				if (retreatAction || retreatFailure)
				{
					CHECK(report.actions.retreat, "ordinary encounter permits retreat");
					const auto retreatRecords = gMercProfiles[21].records.usBattlesRetreated;
					CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id + 1) == Retreat::StaleDecision, "stale retreat cannot choose another battle");
					const auto prevX = group.ubPrevX, prevY = group.ubPrevY;
					for (unsigned fault = 0; fault < 8; ++fault)
					{
						if (fault == 0) SetPendingNewScreen(MSG_BOX_SCREEN);
						if (fault == 1) LockPauseState(99);
						if (fault == 2) actor.assignment().current() = ASSIGNMENT_POW;
						if (fault == 3) actor.featureFlags().primaryFlags() |= SOLDIER_AIRDROP;
						if (fault == 4) group.ubPrevX = group.ubSectorX;
						if (fault == 5) group.ubPrevY = 255;
						if (fault == 6) SectorInfo[SECTOR(10, 1)].ubTraversability[3] = GROUNDBARRIER;
						if (fault == 7) gfProcessingGameEvents = TRUE;
						CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) != Retreat::Retreated && !state.failure() &&
							!group.fBetweenSectors && state.size() == 1 && queue.head() == sentinel.event &&
							gMercProfiles[21].records.usBattlesRetreated == retreatRecords && GetWorldTotalSeconds() == pending.worldSeconds &&
							GetGameSimulationRandomSource()->checkpoint() == preparedRng, "unsafe retreat is rejected before native records/routes/events");
						SetPendingNewScreen(NO_PENDING_SCREEN); UnLockPauseState(); actor.assignment().current() = 0;
						actor.featureFlags().primaryFlags() &= ~SOLDIER_AIRDROP; group.ubPrevX = prevX; group.ubPrevY = prevY;
						SectorInfo[SECTOR(10, 1)].ubTraversability[3] = ROAD; gfProcessingGameEvents = FALSE;
					}
					SectorInfo[SECTOR(10, 1)].ubNumberOfCivsAtLevel[0] = 1;
					CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::AutoResolveRequired &&
						!group.fBetweenSectors && state.size() == 1, "militia cannot be abandoned without the native autoresolve continuation");
					SectorInfo[SECTOR(10, 1)].ubNumberOfCivsAtLevel[0] = 0;
					auto conflict = queue.schedule({pending.worldSeconds + 600, group.ubGroupID, 0, ONETIME_EVENT, EVENT_GROUP_ARRIVAL, 0});
					CHECK(conflict && RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::NativeContextUnavailable &&
						!group.fBetweenSectors, "retreat never posts a duplicate native group arrival");
					(void)queue.erase(conflict.event);
					auto* route = static_cast<PathSt*>(MemAlloc(sizeof(PathSt))); *route = {};
					actor.strategicPath().adopt(route); route->pNext = route;
					CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::GroupChanged &&
						actor.strategicPath().head() == route, "cyclic retreat route rejects before any native cleanup");
					route->pNext = nullptr;
					repository.resolve(1)->strategicPath().rebind(route);
					CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::GroupChanged &&
						actor.strategicPath().head() == route, "aliased retreat routes cannot be double freed");
					(void)repository.resolve(1)->strategicPath().release(); actor.strategicPath().reset();
					CampaignEventQueue originalQueue;
					if (retreatFailure)
					{
						CampaignEventQueue full(retreatWarningFailure ? 2 : 1);
						CHECK(full.schedule(sentinel.event->snapshot()), "bounded queue fault retains unrelated pending event");
						queue.swap(originalQueue); queue.swap(full);
					}
					const auto result = RetreatFromDedicatedCoopArrivalBattle(pending.id);
					if (retreatFailure)
					{
						CHECK(result == Retreat::Failed && state.failure() && state.size() == 1 && GamePaused(), "partial native retreat failure latches without decision consumption");
						CHECK(state.captureObservation(observation) && observation.stage == ObservationStage::Failed &&
							!observation.nativeRetreat, "failed retreat cannot continue advertising native battle choices");
						const auto failedRng = GetGameSimulationRandomSource()->checkpoint();
						const auto failedRecords = gMercProfiles[21].records.usBattlesRetreated;
						for (unsigned retry = 0; retry < 100; ++retry)
							CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::Failed &&
								gMercProfiles[21].records.usBattlesRetreated == failedRecords && GetGameSimulationRandomSource()->checkpoint() == failedRng,
								"partial retreat cannot replay native side effects");
					}
					else
					{
						CHECK(result == Retreat::Retreated && !state.failure() && !state.size() && !IsHeadlessPreBattleActive() &&
							group.fBetweenSectors && group.ubNextX == 9 && group.ubNextY == 1 &&
							(group.uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE) &&
							actor.deployment().isBetweenSectors() && repository.resolve(1)->deployment().isBetweenSectors() &&
							gMercProfiles[21].records.usBattlesRetreated == retreatRecords + 1 && queue.head() == sentinel.event &&
							GamePaused() && !IsJa2TacticalWorldLoaded() && GetWorldTotalSeconds() == pending.worldSeconds,
							"native retreat departs toward previous sector and retains the exact clock and unrelated event");
						CHECK(state.captureObservation(observation) && !observation.decision, "successful retreat explicitly clears the pending arrival observation");
						const auto committed = GetGameSimulationRandomSource()->checkpoint();
						const auto events = queue.size();
						for (unsigned retry = 0; retry < 100; ++retry)
							CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::NotPending && queue.size() == events &&
								GetGameSimulationRandomSource()->checkpoint() == committed && gMercProfiles[21].records.usBattlesRetreated == retreatRecords + 1,
								"duplicate retreat does not repeat native movement, records or enemy response");
						// Remove only the test's unrelated sentinel, then let actual
						// native movement events complete the return leg to empty A9.
						(void)queue.erase(sentinel.event);
						CHECK(TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_60MINS), "retreat leaves time available for a later explicit resume");
						for (unsigned frame = 0; frame < 300 && group.fBetweenSectors; ++frame)
							(void)AdvanceClockFromFixedStep(scheduler, 10000);
						CHECK(!group.fBetweenSectors && group.ubSectorX == 9 && group.ubSectorY == 1 &&
							!actor.deployment().isBetweenSectors() && !repository.resolve(1)->deployment().isBetweenSectors() &&
							!DedicatedCoopArrivalDecisionPending() && !IsJa2TacticalWorldLoaded() &&
							LaptopSaveInfo.dMilitiaVolunteerPool == volunteers + 11, "native event processing completes the retreat and its actual return-sector Lua hook, without teleporting or loading a world");
						StopTimeCompression(); PauseGame();
					}
					return finishFixture();
				}
				const auto choice = report.actions.tacticalPlacement ? Deploy::Spread : Deploy::Forced;
				CHECK(EnterDedicatedCoopArrivalBattle(pending.id + 1, choice) == Enter::StaleDecision, "stale entry cannot act on a later battle");
				CHECK(EnterDedicatedCoopArrivalBattle(pending.id, report.actions.tacticalPlacement ? Deploy::Forced : Deploy::Spread) ==
					(report.actions.tacticalPlacement ? Enter::DeploymentRequired : Enter::UnsupportedDecision),
					"native forced insertion and explicit Spread are not interchangeable; deployment is never skipped");
				for (unsigned fault = 0; fault < 8; ++fault)
				{
					if (fault == 0) gfProcessingGameEvents = TRUE;
					if (fault == 1) gfEnterTacticalPlacementGUI = TRUE;
					if (fault == 2) gfTacticalPlacementGUIActive = TRUE;
					if (fault == 3) actor.vitals().health() = 0;
					if (fault == 4) actor.featureFlags().primaryFlags() |= SOLDIER_AIRDROP;
					if (fault == 5) actor.assignment().current() = ASSIGNMENT_POW;
					if (fault == 6) SetJa2TacticalWorldSector(10, 1, 0);
					if (fault == 7) SetPendingNewScreen(MSG_BOX_SCREEN);
					CHECK(EnterDedicatedCoopArrivalBattle(pending.id, choice) != Enter::Entered && !state.failure() &&
						!IsJa2TacticalWorldLoaded() && state.size() == 1 && GetGameSimulationRandomSource()->checkpoint() == preparedRng,
						"unsafe native entry rejects before loading, RNG, decision consumption or route cleanup");
					gfProcessingGameEvents = gfEnterTacticalPlacementGUI = gfTacticalPlacementGUIActive = FALSE;
					actor.vitals().health() = 100; actor.featureFlags().primaryFlags() &= ~SOLDIER_AIRDROP;
					actor.assignment().current() = 0; SetJa2TacticalWorldSector(0, 0, -1);
					SetPendingNewScreen(NO_PENDING_SCREEN);
				}
				gfUseAlternateMap = TRUE;
				for (unsigned retry = 0; retry < 100; ++retry)
					CHECK(EnterDedicatedCoopArrivalBattle(pending.id, choice) == Enter::MapUnavailable && gfUseAlternateMap &&
						GetGameSimulationRandomSource()->checkpoint() == preparedRng && state.size() == 1 && !state.failure() &&
						IsHeadlessPreBattleActive() && !IsHeadlessPreBattleEntryInProgress() && !IsJa2TacticalWorldLoaded(),
						"missing exact map rejects without placeholder load, alternate-map consumption, RNG or losing the battle");
				gfUseAlternateMap = FALSE;
				auto* path = static_cast<PathSt*>(MemAlloc(sizeof(PathSt)));
				*path = {}; path->uiSectorId = CALCULATE_STRATEGIC_INDEX(10, 1);
				actor.strategicPath().adopt(path); path->pNext = path;
				CHECK(EnterDedicatedCoopArrivalBattle(pending.id, choice) == Enter::GroupChanged &&
					actor.strategicPath().head() == path && state.size() == 1, "cyclic route rejected before native entry frees any paths");
				path->pNext = nullptr;
				repository.resolve(1)->strategicPath().rebind(path);
				CHECK(EnterDedicatedCoopArrivalBattle(pending.id, choice) == Enter::GroupChanged &&
					actor.strategicPath().head() == path, "aliased member paths rejected before double-free native cleanup");
				(void)repository.resolve(1)->strategicPath().release();
				actor.strategicPath().reset();
				for (unsigned retry = 0; retry < 100; ++retry)
				{
					NativePreBattlePreparation duplicate;
					CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, duplicate) == Prepared::Prepared && SamePreparation(duplicate, report), "valid retry returns cached preparation");
					(void)AdvanceClockFromFixedStep(scheduler, 10000);
					InitPreBattleInterface(&group, TRUE); HandlePreBattleInterfaceStates();
				}
				CHECK(GetGameSimulationRandomSource()->checkpoint() == preparedRng && gAmbushRadiusModifier == report.ambushRadiusModifier &&
					actor.morale().tacticalModifier() == morale &&
					gMercProfiles[actor.identity().profile()].records.usAmbushesExperienced == records && !gfPreBattleInterfaceActive &&
					queue.head() == sentinel.event && GetWorldTotalSeconds() == pending.worldSeconds, "retries and accidental GUI continuations cannot reroll or repeat native side effects");
				const auto oldActor = GetJa2TacticalEntityId(actor);
				CHECK(ReleaseJa2TacticalEntity(actor), "native actor slot released after preparation");
				++actor.identity().incarnation();
				CHECK(AdoptJa2TacticalEntity(actor) && GetJa2TacticalEntityId(actor) != oldActor, "native actor slot reincarnated after preparation");
				members[0].actor = GetJa2TacticalEntityId(actor);
				CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::GroupChanged,
					"cached preparation cannot follow a replaced member inside the same group identity");
				CHECK(state.captureObservation(observation) && observation.stage == ObservationStage::Unsupported &&
					!observation.involvedMercs && !observation.nativeEnterSector,
					"failed revalidation hides stale native choices without discarding or replaying their preparation");
				CHECK(EnterDedicatedCoopArrivalBattle(pending.id, choice) == Enter::GroupChanged,
					"entry cannot follow a replaced actor even inside the same group");
				CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::GroupChanged,
					"retreat cannot follow a replaced actor even inside the same group");
				CHECK(ReleaseJa2StrategicGroup(group) && AdoptJa2StrategicGroup(group) &&
					PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::GroupChanged, "prepared reply cannot follow a reincarnated group slot");
				if (option("--battle"))
				{
					UnbindDedicatedCoopArrivalState(state);
					CHECK(BindDedicatedCoopArrivalState(other) && DeferDedicatedCoopArrival(Kind::Battle, &group, &group) && other.front(),
						"replacement runtime owns a separate pending encounter");
					if (!other.front()) return 1;
					CHECK(PrepareDedicatedCoopArrivalBattle(other.front()->id, report) == Prepared::Prepared, "replacement runtime prepares its own native context");
					state.reset(); UnbindDedicatedCoopArrivalState(state);
					CHECK(IsHeadlessPreBattleActive() && other.preparedBattle() && DedicatedCoopArrivalDecisionPending(),
						"late reset/teardown of an unbound runtime cannot clear its replacement's logical battle");
					CHECK(DeferDedicatedCoopArrival(Kind::WildernessNpc, &group) && other.size() == 2 &&
						EnterDedicatedCoopArrivalBattle(other.front()->id, Deploy::Spread) == Enter::OtherDecisionsPending &&
						RetreatFromDedicatedCoopArrivalBattle(other.front()->id) == Retreat::OtherDecisionsPending &&
						other.size() == 2 && !IsJa2TacticalWorldLoaded(), "entry cannot invalidate another queued worldless continuation");
					UnbindDedicatedCoopArrivalState(other);
				}
			}
		}
	}
	else if (stale)
	{
		CHECK(ReleaseJa2StrategicGroup(group) && AdoptJa2StrategicGroup(group) && GetJa2StrategicGroupId(20) != identity, "same raw slot reincarnated");
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::GroupChanged && state.size() == 1, "stale reply cannot operate on a replacement group");
	}
	else if (invalid)
	{
		group.next = &group;
		CHECK(DeferDedicatedCoopArrival(Kind::WildernessNpc, &group) && state.failure() && state.size() == 1 &&
			state.front()->id == pending.id, "damaged native graph fails closed without replacing the accepted decision");
		group.next = nullptr;
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::NativeContextUnavailable &&
			!TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_60MINS), "capture failure cannot be acknowledged away or resumed");
	}
	else if (multiple)
	{
		// Two valid groups at the same timestamp must not share the GUI's single
		// prompting-group slot or lose the second notice.
		later.ubGroupID = 21; later.usGroupTeam = OUR_TEAM; later.ubGroupSize = 1;
		later.ubSectorX = 10; later.ubSectorY = 1; later.ubTransportationMask = FOOT;
		group.ubGroupSize = 1; members[0].next = nullptr; later.pPlayerList = &members[1];
		repository.resolve(1)->deployment().groupId() = 21;
		group.next = &later; CHECK(AdoptJa2StrategicGroup(later), "second exact NPC group adopted");
		CHECK(HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote(&later) && state.size() == 2 && state.front()->id == pending.id,
			"second native NPC notice retained in FIFO order");
		CHECK(state.captureObservation(observation) && observation.decision == pending.id && observation.pendingCount == 2,
			"another native notice updates the count without replacing the pending front");
		CHECK(ReplyToDedicatedCoopArrival(pending.id + 1, Reply::Acknowledge) == Result::StaleDecision && state.size() == 2,
			"out-of-order reply cannot consume either pending group");
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::Applied && state.size() == 1 &&
			state.front()->group == GetJa2StrategicGroupId(21), "acknowledging first group reveals exact second decision");
		CHECK(state.captureObservation(observation) && observation.decision == state.front()->id && observation.pendingCount == 1,
			"native acknowledgment publishes the next exact FIFO decision");
		CHECK(ReplyToDedicatedCoopArrival(state.front()->id, Reply::Acknowledge) == Result::Applied && !state.size() && GamePaused(),
			"second group can be acknowledged separately without resuming time");
	}
	else if (capacity)
	{
		// Different native observation times create distinct requests. Capacity
		// failure retains every accepted decision and keeps the clock blocked.
		for (std::size_t i = 1; i <= DedicatedCoopArrivalState::Capacity; ++i)
		{
			RestoreJa2CampaignClock(pending.worldSeconds + static_cast<UINT32>(i), pending.worldSeconds + static_cast<UINT32>(i));
			CHECK(DeferDedicatedCoopArrival(Kind::WildernessNpc, &group), "bounded capture handles every notice");
		}
		CHECK(!DedicatedCoopArrivalsSavable(), "a failed decision host is not saved");
		CHECK(state.size() == DedicatedCoopArrivalState::Capacity && state.failure() && state.front()->id == pending.id &&
			DedicatedCoopArrivalDecisionPending() && !TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_60MINS), "overflow fails closed without dropping or answering an older decision");
	}
	else
	{
		gfProcessingGameEvents = TRUE;
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::NativeContextUnavailable, "reentrant event reply rejected");
		gfProcessingGameEvents = FALSE;
		SetPendingNewScreen(MSG_BOX_SCREEN);
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::NativeContextUnavailable && state.size() == 1,
			"NPC acknowledgment cannot bypass a different queued native dialog");
		SetPendingNewScreen(NO_PENDING_SCREEN);
		RestoreJa2CampaignClock(pending.worldSeconds + 1, pending.worldSeconds + 1);
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::NativeContextUnavailable, "changed native clock invalidates the old reply context");
		RestoreJa2CampaignClock(pending.worldSeconds, pending.worldSeconds);
		group.next = &group;
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::GroupChanged, "cyclic native graph bounded before identity gateway");
		group.next = nullptr;
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Stop) == Result::UnsupportedDecision && state.size() == 1 && !group.pWaypoints,
			"stock's OK box where the route ends has no Stop (S4c)");
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::Applied && !DedicatedCoopArrivalDecisionPending() &&
			GamePaused() && GetWorldTotalSeconds() == pending.worldSeconds && queue.head() == sentinel.event, "exact final acknowledgment consumes once and leaves time paused");
		CHECK(ReplyToDedicatedCoopArrival(pending.id, Reply::Acknowledge) == Result::NotPending, "duplicate acknowledgment has no second effect");
		CHECK(state.captureObservation(observation) && CoopSession::SameCoopCampaignArrival(observation, {}),
			"native final acknowledgment publishes a canonical empty replacement, not stale choices");
		if (nonfinal)
		{
			// A route that goes on (e.g. a multi-leg order) meets the NPC too:
			// stock's Continue/Stop box (S4c). Stop first, then a second notice
			// on the same route that continues.
			const auto route = [&]() {
				auto* waypoint = static_cast<WAYPOINT*>(MemAlloc(sizeof(WAYPOINT)));
				*waypoint = {}; waypoint->x = 11; waypoint->y = 1; group.pWaypoints = waypoint;
				for (unsigned i = 0; i < 2; ++i)
				{
					auto* path = static_cast<PathSt*>(MemAlloc(sizeof(PathSt))); *path = {}; path->uiSectorId = 28;
					auto* tail = static_cast<PathSt*>(MemAlloc(sizeof(PathSt))); *tail = {}; tail->uiSectorId = 29;
					path->pNext = tail; tail->pPrev = path;
					repository.resolve(i)->strategicPath().adopt(path);
				}
			};
			route();
			// Stock's text names the first merc's squad, read when the notice comes.
			for (unsigned i = 0; i < 2; ++i) repository.resolve(i)->assignment().current() = 2;
			CHECK(HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote(&group) && state.front() && !state.front()->finalDestination &&
				state.front()->squad == 2, "native wilderness rule defers the route with the first merc's squad");
			if (!state.front()) return 1;
			CHECK(state.captureObservation(observation) && observation.kind == CoopSession::CoopCampaignArrivalKind::WildernessNpc &&
				observation.squad == 2 && !observation.finalDestination, "the notice publishes stock's squad for its text");
			for (unsigned i = 0; i < 2; ++i) repository.resolve(i)->assignment().current() = 0;
			const auto next = state.front()->id;
			CHECK(next > pending.id && ReplyToDedicatedCoopArrival(pending.id, Reply::Stop) == Result::StaleDecision && group.pWaypoints,
				"old acknowledgment cannot stop a later route");
			auto* path = const_cast<PathSt*>(repository.resolve(1)->strategicPath().head());
			auto* tail = path->pNext; path->pNext = path;
			CHECK(ReplyToDedicatedCoopArrival(next, Reply::Stop) == Result::GroupChanged &&
				ReplyToDedicatedCoopArrival(next, Reply::Acknowledge) == Result::GroupChanged && group.pWaypoints &&
				!repository.resolve(0)->strategicPath().empty(), "cyclic actor path rejected before freeing or walking any member's route");
			path->pNext = tail;
			CHECK(ReplyToDedicatedCoopArrival(next, Reply::Stop) == Result::Applied && !group.pWaypoints && GamePaused() &&
				repository.resolve(0)->strategicPath().empty() && repository.resolve(1)->strategicPath().empty(), "stop clears every ordinary native route, never resumes time");
			// Stock's Continue: the group walks on toward the route's next sector,
			// as any arrival on the way does (Phase 6.1's multi-leg route).
			route();
			CHECK(HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote(&group) && state.front() && !state.front()->finalDestination,
				"the same route meets the NPC again");
			if (!state.front()) return 1;
			const auto onward = state.front()->id;
			CHECK(onward > next && ReplyToDedicatedCoopArrival(onward, Reply::Acknowledge) == Result::Applied && !state.size() &&
				GamePaused() && group.fBetweenSectors && group.ubNextX == 11 && group.ubNextY == 1 && group.pWaypoints,
				"Continue walks the route on to its next sector and leaves time paused");
			CHECK(state.captureObservation(observation) && CoopSession::SameCoopCampaignArrival(observation, {}),
				"Continue publishes a canonical empty replacement");
		}
	}
	return finishFixture();
}
