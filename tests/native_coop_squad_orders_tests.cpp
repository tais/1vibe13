// A co-op group order on the server's own world: the real pathfinder and the real checks
// of a single order. Only the queue the commands go into is a fake, so nobody walks and
// the same group can be sent again and again.
#include "Animation Control.h"
#include "CampaignPackage.h"
#include "DedicatedCoopPlayerPause.h"
#include "DedicatedCoopSquadOrders.h"
#include "DedicatedCoopTacticalHost.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "MemMan.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "renderworld.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "World Tile Map.h"
#include "connect.h"
#include "random.h"
#include "sgp.h"
#include "structure.h"
#include "worlddef.h"
#include "worldman.h"

#include <Engine/Adapters/JA2/TacticalCommandService.h>
#include <Engine/Core/ByteStorage.h>
#include <Engine/Core/EngineServices.h>
#include <Engine/Core/SimulationRandom.h>
#include <Engine/Core/TimeSource.h>
#include <Multiplayer/CoopBook.h>
#include <Multiplayer/CoopSquadOrders.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <variant>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "unexpected shutdown: %s\n", message ? message : ""); std::exit(1); }

using namespace CoopSession;

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, m); } } while (0)

constexpr char CampaignId[] = "fixture.squad-orders-campaign";

class Campaign final : public EnginePackage
{
public:
	const PackageDescriptor& descriptor() const override { return descriptor_; }
	bool activate() noexcept override { return true; }
	void deactivate() noexcept override {}
private:
	PackageDescriptor descriptor_{ContentManifest{CampaignId, "1.0", ContentApiVersion{1, 0}, {}}, PackageKind::Campaign};
};

class Commands final : public TacticalCommandService
{
public:
	TacticalCommandSubmissionResult submit(const std::string&, const SimulationCommand& command) noexcept override
	{
		given.push_back(command);
		return {TacticalCommandSubmissionError::None, given.size()};
	}
	TacticalCommandInboxLimits limits() const noexcept override { return {}; }
	TacticalCommandInboxSummary summary() const noexcept override { return {}; }
	TacticalCommandSnapshotError snapshot(TacticalCommandInboxSnapshot& output) const noexcept override
	{
		output = TacticalCommandInboxSnapshot{};
		return TacticalCommandSnapshotError::None;
	}
	std::vector<SimulationCommand> given;
};

class NoReceipts final : public DedicatedCoopTacticalReceiptSink
{
public:
	bool publish(const CoopTacticalIntentReceipt&) noexcept override { ++count; return true; }
	std::size_t count = 0;
};

PeerIdentity Player(std::uint8_t number)
{
	PeerIdentity player{};
	player.front() = number;
	return player;
}

CoopSquadResultPage Told(const CoopBookView& view)
{
	CoopBookPublisher book;
	WriteDedicatedCoopSquadOrders(view, book);
	CoopSquadResultPage told;
	book.flush(TransportPeer{1}, 1, [&](const std::uint8_t* bytes, std::size_t size) {
		CoopBookPage page;
		CHECK(DecodeCoopBookPage(bytes, size, page), "a page of the book");
		if (page.chapter == CoopBookChapter::SquadOrders && page.number == CoopSquadPage::Result)
			CHECK(ReadCoopSquadResultPage(page.bytes, told), "who could not, and why");
		return true;
	});
	return told;
}

CoopSquadReason ReasonOf(const CoopSquadResultPage& told, const TacticalEntityId& merc)
{
	for (const CoopSquadRefusal& row : told.refused) if (row.merc == merc) return row.reason;
	return CoopSquadReason::None;
}
}

int main()
{
	// The world: flat ground everywhere, real time, and four mercs of the players' team.
	CHECK(InitializeMemoryManager(), "memory manager");
	CHECK(InstallGameSimulationRandom(20261225) == GameSimulationRandomInstallError::None, "random numbers");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"the native runtime starts");
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots(); ResetJa2TacticalActorRosters(); ResetJa2TacticalInterruptForNewWorld();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "the world's tiles");
	gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
	if (!gubWorldMovementCosts || !GetWorldTileMapSize() || failures) return 1;
	std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	CHECK(InitPathAI(), "the native pathfinder");
	RestoreJa2TacticalTurnState(ACTIVE, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM; gusSelectedSoldier = NOBODY;
	is_networked = is_client = is_server = false;
	gGameOptions.fNewTraitSystem = FALSE;
	gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = FALSE;
	APBPConstants[AP_MAXIMUM] = 100;
	APBPConstants[AP_GET_WOUNDED_DIVISOR] = 4;
	APBPConstants[AP_MOVEMENT_FLAT] = 4;
	APBPConstants[AP_MODIFIER_WALK] = 0;
	APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
	for (auto& team : gTacticalStatus.Team) { team.bFirstID = SoldierID{1}; team.bLastID = SoldierID{0}; }
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{4};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{7};

	const INT32 corner = 20546, target = 18965;
	const INT32 stands[4] = {corner, corner + 2, corner + 4, corner + 10 * WORLD_COLS};
	TacticalActor* mercs[4]{};
	TacticalEntityId ids[4];
	for (UINT16 i = 0; i < 4; ++i)
	{
		TacticalActor& merc = *repository.resolve(4 + i);
		mercs[i] = &merc;
		merc.identity().id() = SoldierID{static_cast<UINT16>(4 + i)}; merc.identity().incarnation() = 5u + i;
		merc.identity().profile() = NO_PROFILE; merc.identity().bodyType() = REGMALE;
		merc.roster().active() = merc.roster().inSector() = TRUE;
		merc.roster().team() = OUR_TEAM; merc.status().flags() = SOLDIER_PC;
		merc.assignment().current() = 0;
		merc.vitals().health() = merc.vitals().maximumHealth() = 80;
		merc.vitals().breath() = merc.vitals().maximumBreath() = 76;
		merc.actionPoints().current() = 82;
		merc.position().gridNo() = stands[i]; merc.position().level() = FIRST_LEVEL;
		merc.position().direction() = NORTH; merc.pathing().desiredDirection() = NORTH;
		merc.movement().mode() = WALKING;
		merc.animationPlayback().state() = STANDING;
		merc.pathing().destinationGrid() = merc.pathing().finalDestinationGrid() = stands[i];
		merc.pathing().pathIndex() = merc.pathing().pathSize() = 0;
		CHECK(AdoptJa2TacticalEntity(merc), "a merc of the squad");
		ids[i] = GetJa2TacticalEntityId(merc);
	}
	// The fourth stands walled in.
	for (const INT32 step : {-WORLD_COLS - 1, -WORLD_COLS, -WORLD_COLS + 1, -1, 1, WORLD_COLS - 1, WORLD_COLS, WORLD_COLS + 1})
		std::memset(gubWorldMovementCosts[stands[3] + step], TRAVELCOST_BLOCKED, MAXDIR * 2);

	DedicatedServerOptions options;
	options.enabled = true;
	options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	GAME_SETTINGS settings = {};
	GAME_OPTIONS gameOptions = {};
	MemoryByteStorage storage;
	EngineServices services{ZeroTimeSource::instance(), *GetGameSimulationRandomSource(), storage};
	Campaign campaign;
	GameContext context(settings, gameOptions, GameCapabilities{}, services);
	CHECK(context.packages().registerPackage(campaign) == PackageRegistrationError::None &&
		context.packages().activate(CampaignId) == PackageActivationError::None, "a campaign is played");
	DedicatedCoopTacticalJa2LiveState live(context);
	Commands commands;
	NoReceipts receipts;
	const auto host = std::make_unique<DedicatedCoopTacticalHost>(live, commands, receipts, CampaignId);
	const DedicatedCoopSquadHostLease lease(*host);
	if (failures) return 1;

	CoopBookView view;
	view.player = Player(1);
	view.tactical = true;
	view.worldGeneration = 1;
	view.mercs = {ids[0], ids[1], ids[2], ids[3]};

	CoopGroupOrder group;
	const auto send = [&] {
		commands.given.clear();
		CoopBookWriter bytes;
		WriteCoopGroupOrder(bytes, group);
		CoopBookOrder order;
		order.bytes = bytes.bytes();
		return RunDedicatedCoopGroupOrder(view, order).outcome;
	};
	// Where this merc was sent by the last order; -1 for nowhere.
	const auto sentTo = [&](int merc) {
		INT32 tile = -1;
		for (const SimulationCommand& command : commands.given)
			if (const auto* move = std::get_if<MoveToGridCommand>(&command); move && move->soldier == ids[merc]) tile = move->destinationGrid;
		return tile;
	};

	// One of the group cannot come: the others go, each to a tile of their own.
	group.action = CoopGroupAction::Move;
	group.tile = target;
	group.mercs = {ids[0], ids[1], ids[2], ids[3]};
	CHECK(send() == CoopBookOutcome::Applied, "the group goes");
	const INT32 went[3] = {sentTo(0), sentTo(1), sentTo(2)};
	CHECK(went[0] == target, "the selected merc gets the tile itself");
	CHECK(went[1] >= 0 && went[2] >= 0 && went[1] != went[2] && went[1] != target && went[2] != target &&
		PythSpacesAway(went[1], target) == 1 && PythSpacesAway(went[2], target) == 1, "the others stand beside them");
	CHECK(sentTo(3) == -1 && commands.given.size() == 3, "who is walled in stays");
	CoopSquadResultPage told = Told(view);
	const std::uint32_t firstSerial = told.serial;
	CHECK(told.serial != 0 && told.action == CoopGroupAction::Move && told.refused.size() == 1 &&
		ReasonOf(told, ids[3]) == CoopSquadReason::NoPath, "and the player hears who and why");
	CHECK(receipts.count == 0, "no receipt goes to a player who gave no single order");

	// Only the player's own mercs obey: the third is the teammate's.
	view.mercs = {ids[0], ids[1]};
	group.mercs = {ids[0], ids[1], ids[2]};
	CHECK(send() == CoopBookOutcome::Applied && sentTo(0) == target && sentTo(1) >= 0 && sentTo(2) == -1,
		"a teammate's merc is not commanded");
	told = Told(view);
	CHECK(told.serial == firstSerial + 1 && told.refused.size() == 1 && ReasonOf(told, ids[2]) == CoopSquadReason::Unavailable,
		"and named as nobody of theirs");
	view.mercs = {ids[2]};
	view.player = Player(2);
	CHECK(Told(view).serial == 0, "the teammate hears nothing of it");
	view.player = Player(1);
	view.mercs = {ids[0], ids[1], ids[2], ids[3]};

	// Nobody is lent a mine the squad knows of; one it doesn't know of is not hinted at.
	group.mercs = {ids[0], ids[1], ids[2]};
	GetMapElement(went[1]).uiFlags |= MAPELEMENT_PLAYER_MINE_PRESENT;
	CHECK(send() == CoopBookOutcome::Applied && sentTo(1) >= 0 && sentTo(2) >= 0 && sentTo(1) != went[1] && sentTo(2) != went[1],
		"a known mine is no place to stand");
	GetMapElement(went[1]).uiFlags &= ~MAPELEMENT_PLAYER_MINE_PRESENT;
	GetMapElement(went[1]).uiFlags |= MAPELEMENT_ENEMY_MINE_PRESENT;
	CHECK(send() == CoopBookOutcome::Applied && sentTo(1) == went[1] && sentTo(2) == went[2], "an unknown one changes nothing");
	GetMapElement(went[1]).uiFlags &= ~MAPELEMENT_ENEMY_MINE_PRESENT;

	// The places to each other, the whole squad without its sleepers, and running.
	group.mode = CoopGroupMode::Formation;
	CHECK(send() == CoopBookOutcome::Applied && sentTo(0) == target - 2 && sentTo(1) == target && sentTo(2) == target + 2,
		"in formation they keep their places");
	group.mode = CoopGroupMode::LeaveSleepers | CoopGroupMode::Run;
	mercs[1]->assignment().fallAsleep();
	CHECK(send() == CoopBookOutcome::Applied && commands.given.size() == 2 && sentTo(1) == -1, "a sleeper is let lie");
	CHECK(std::all_of(commands.given.begin(), commands.given.end(), [](const SimulationCommand& command) {
		const auto* move = std::get_if<MoveToGridCommand>(&command);
		return move && move->movementMode == RUNNING;
	}), "the others run");
	mercs[1]->assignment().wakeUp();
	group.mode = 0;

	// Turns that began while the order was on its way.
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	CHECK(send() == CoopBookOutcome::NotNow && commands.given.empty(), "nobody spends their points on an old click");
	RestoreJa2TacticalTurnState(ACTIVE, OUR_TEAM, 0);

	// A pause: no order runs in it, both read whose it is, and afterwards all is as before.
	const auto pause = [&](bool on, std::uint32_t serial) {
		CoopBookWriter bytes;
		WriteCoopPauseOrder(bytes, CoopPauseOrder{on, serial});
		CoopBookOrder order;
		order.bytes = bytes.bytes();
		return RunDedicatedCoopPlayerPause(view, order).outcome;
	};
	CHECK(pause(true, 0) == CoopBookOutcome::Applied && DedicatedCoopPlayersPaused(), "a player pauses");
	const std::uint32_t serial = DedicatedCoopPlayerPause().serial();
	CHECK(send() == CoopBookOutcome::NotNow && commands.given.empty(), "nobody is sent anywhere meanwhile");
	view.player = Player(2);
	CHECK(pause(true, 0) == CoopBookOutcome::Applied && DedicatedCoopPlayerPause().by() == Player(1), "the first pause stands");
	CHECK(pause(false, serial + 1) == CoopBookOutcome::Applied && DedicatedCoopPlayersPaused(), "a key for another pause ends none");
	CHECK(pause(false, serial) == CoopBookOutcome::Applied && !DedicatedCoopPlayersPaused(), "the other player goes on");
	view.player = Player(1);
	CHECK(send() == CoopBookOutcome::Applied && sentTo(0) == target, "and orders run again");

	ShutDownPathAI();
	MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr;
	ReleaseWorldTileMap();
	std::printf("native co-op squad orders: %d failures\n", failures);
	return failures ? 1 : 0;
}
