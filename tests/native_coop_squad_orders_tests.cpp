// A co-op group order on the server's own world: the real pathfinder and the real checks
// of a single order. Only the queue the commands go into is a fake, so nobody walks and
// the same group can be sent again and again.
#include "Animation Control.h"
#include "CampaignPackage.h"
#include "DedicatedCoopPlayerPause.h"
#include "DedicatedCoopPlayers.h"
#include "DedicatedCoopSquadOrders.h"
#include "DedicatedCoopTacticalHost.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "MemMan.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "renderworld.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorVisibility.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "World Items.h"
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
#include <Multiplayer/CoopPlayers.h>
#include <Multiplayer/CoopSquadOrders.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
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

	// Somebody stands there: seen, the place is theirs; unseen, nothing gives them away.
	TacticalActor& stranger = *repository.resolve(40);
	stranger.identity().id() = SoldierID{40};
	stranger.roster().team() = CIV_TEAM; stranger.roster().side() = 1;
	stranger.aiBehavior().neutral() = TRUE;
	stranger.position().gridNo() = went[1];
	STRUCTURE body{};
	body.fFlags = STRUCTURE_PERSON;
	body.usStructureID = 40;
	GetMapElement(went[1]).pStructureHead = &body;
	stranger.awareness().visibility() = TRUE;
	CHECK(send() == CoopBookOutcome::Applied && sentTo(1) >= 0 && sentTo(2) >= 0 && sentTo(1) != went[1] && sentTo(2) != went[1],
		"nobody is sent onto somebody");
	stranger.awareness().visibility() = -1;
	CHECK(send() == CoopBookOutcome::Applied && sentTo(1) == went[1] && sentTo(2) == went[2], "nor told where a hidden one stands");
	GetMapElement(went[1]).pStructureHead = nullptr;

	// One of the group stands in a doorway behind somebody: no refusal yet, and they go as
	// soon as the way is clear.
	const INT32 door = stands[3] + 1;
	std::memset(gubWorldMovementCosts[door], TRAVELCOST_FLAT, MAXDIR * 2);
	stranger.position().gridNo() = door;
	stranger.awareness().visibility() = TRUE;
	GetMapElement(door).pStructureHead = &body;
	group.mercs = {ids[0], ids[3]};
	const auto aMoment = [] { std::this_thread::sleep_for(std::chrono::milliseconds(550)); };
	const std::uint32_t before = Told(view).serial;
	CHECK(send() == CoopBookOutcome::Applied && sentTo(0) == target && sentTo(3) == -1 && Told(view).serial == before,
		"who is behind somebody waits");
	aMoment();
	CHECK(Told(view).serial == before && sentTo(3) == -1, "and still waits");
	GetMapElement(door).pStructureHead = nullptr;
	aMoment();
	CHECK(Told(view).serial == before && sentTo(3) >= 0, "and goes when the way is clear");
	commands.given.clear();
	aMoment();
	CHECK(Told(view).serial == before && commands.given.empty(), "once");
	GetMapElement(door).pStructureHead = &body;
	CHECK(send() == CoopBookOutcome::Applied && sentTo(3) == -1, "they wait again");
	GetMapElement(door).pStructureHead = nullptr;
	view.worldGeneration = 2;
	aMoment();
	CHECK(Told(view).serial == before && sentTo(3) == -1, "not in the next sector");
	view.worldGeneration = 1;
	std::memset(gubWorldMovementCosts[door], TRAVELCOST_BLOCKED, MAXDIR * 2);
	group.mercs = {ids[0], ids[1], ids[2]};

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
	group.action = CoopGroupAction::Stance;
	group.mode = CoopGroupMode::Prone;
	CHECK(send() == CoopBookOutcome::NotNow && commands.given.empty(), "nor does the whole group lie down");
	group.mercs = {ids[0]};
	CHECK(send() == CoopBookOutcome::Applied && commands.given.size() == 1 &&
		std::holds_alternative<ChangeStanceCommand>(commands.given.front()) &&
		std::get<ChangeStanceCommand>(commands.given.front()).stance == ANIM_PRONE, "one alone does, in turns too");
	const auto exchange = [&] {
		CoopBookWriter bytes;
		WriteCoopExchangeOrder(bytes, {ids[0], ids[1]});
		CoopBookOrder order;
		order.bytes = bytes.bytes();
		return RunDedicatedCoopExchange(view, order);
	};
	const auto refusedFor = [&](CoopSquadReason reason) {
		const CoopBookAnswer answer = exchange();
		return answer.outcome == CoopBookOutcome::Refused && answer.detail == static_cast<std::uint32_t>(reason);
	};
	view.mercs = {ids[0]};
	CHECK(refusedFor(CoopSquadReason::Theirs), "in turns nobody spends the points of a teammate's merc");
	RestoreJa2TacticalTurnState(ACTIVE, OUR_TEAM, 0);
	mercs[1]->animationPlayback().state() = WALKING;
	CHECK(refusedFor(CoopSquadReason::NotNow), "nobody changes places with one who walks");
	mercs[1]->animationPlayback().state() = STANDING;

	// Shift+R between two fights: stock's own way, from the ground too and the magazines
	// with it, but only for this player's mercs. Nobody here carries a gun.
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
	gTacticalStatus.fEnemyInSector = FALSE;
	Item[1] = {};
	Item[1].usItemClass = IC_AMMO;
	Item[1].ubClassIndex = 1;
	Item[1].ubPerPocket = 2;
	Magazine[1] = {};
	Magazine[1].ubMagSize = 30;
	Magazine[1].ubCalibre = Magazine[1].ubAmmoType = 1;
	gWorldItems.resize(1);
	guiNumWorldItems = 1;
	gWorldItems[0].initialize();
	gWorldItems[0].fExists = TRUE;
	gWorldItems[0].bVisible = TRUE;
	gWorldItems[0].usFlags = WORLD_ITEM_REACHABLE;
	gWorldItems[0].sGridNo = corner + 1;
	(void)CreateAmmo(1, &gWorldItems[0].object, 50);
	(void)CreateAmmo(1, &mercs[0]->inventory()[BIGPOCK1POS], 10);
	(void)CreateAmmo(1, &mercs[2]->inventory()[BIGPOCK1POS], 10);
	const auto rounds = [](OBJECTTYPE& object) { return static_cast<int>(object[0]->data.ubShotsLeft); };
	view.mercs = {ids[0], ids[1]};
	group.action = CoopGroupAction::Reload;
	group.mode = 0;
	group.mercs = {ids[0], ids[1], ids[2]};
	CHECK(send() == CoopBookOutcome::Applied && commands.given.empty() && rounds(mercs[0]->inventory()[BIGPOCK1POS]) == 30 &&
		rounds(gWorldItems[0].object) == 30, "the magazines are filled from what lies there");
	CHECK(rounds(mercs[2]->inventory()[BIGPOCK1POS]) == 10, "not a teammate's");
	view.mercs = {ids[0], ids[1], ids[2], ids[3]};
	group.action = CoopGroupAction::Move;

	// A pause: both read whose it is. An order it overtook waits in the queue; what would
	// happen at once is refused.
	const auto pause = [&](bool on, std::uint32_t serial) {
		CoopBookWriter bytes;
		WriteCoopPauseOrder(bytes, CoopPauseOrder{on, serial});
		CoopBookOrder order;
		order.bytes = bytes.bytes();
		return RunDedicatedCoopPlayerPause(view, order).outcome;
	};
	CoopBookWriter name;
	name.text(L"Anna", MaximumCoopPlayerNameUnits);
	CoopBookOrder called;
	called.bytes = name.bytes();
	CHECK(RunDedicatedCoopPlayerName(view, called).outcome == CoopBookOutcome::Applied, "a player has a name");
	CHECK(pause(true, 0) == CoopBookOutcome::Applied && DedicatedCoopPlayersPaused(), "a player pauses");
	CHECK(DedicatedCoopPlayerPause().name() == L"Anna", "and the box has the name the others know them by");
	const std::uint32_t serial = DedicatedCoopPlayerPause().serial();
	CHECK(send() == CoopBookOutcome::Applied && sentTo(0) == target, "the order under way is not lost");
	group.action = CoopGroupAction::Reload;
	CHECK(send() == CoopBookOutcome::NotNow && rounds(mercs[2]->inventory()[BIGPOCK1POS]) == 10 &&
		exchange().outcome == CoopBookOutcome::NotNow, "nothing changes while the world stands still");
	group.action = CoopGroupAction::Move;
	view.player = Player(2);
	CHECK(pause(true, 0) == CoopBookOutcome::Applied && DedicatedCoopPlayerPause().by() == Player(1), "the first pause stands");
	CHECK(pause(false, serial + 1) == CoopBookOutcome::Applied && DedicatedCoopPlayersPaused(), "a key for another pause ends none");
	CHECK(pause(false, serial) == CoopBookOutcome::Applied && !DedicatedCoopPlayersPaused(), "the other player goes on");
	view.player = Player(1);
	CHECK(send() == CoopBookOutcome::Applied && sentTo(0) == target, "and orders run again");

	// A click on a militia, in stock's order: who sees nobody, who only has to come closer,
	// and who can't answer.
	TacticalActor& militia = *repository.resolve(41);
	militia.identity().id() = SoldierID{41}; militia.identity().incarnation() = 20;
	militia.identity().profile() = NO_PROFILE; militia.identity().bodyType() = REGMALE;
	militia.roster().active() = militia.roster().inSector() = TRUE;
	militia.roster().team() = MILITIA_TEAM;
	militia.vitals().health() = militia.vitals().maximumHealth() = 80;
	militia.vitals().breath() = militia.vitals().maximumBreath() = 76;
	militia.position().gridNo() = target; militia.position().level() = FIRST_LEVEL;
	militia.position().direction() = NORTH; militia.pathing().desiredDirection() = NORTH;
	militia.animationPlayback().state() = STANDING;
	militia.awareness().visibility() = TRUE;
	CHECK(AdoptJa2TacticalEntity(militia), "a militia in the sector");
	body.fFlags = STRUCTURE_PERSON | STRUCTURE_TRANSPARENT;
	body.usStructureID = 41;
	GetMapElement(target).pStructureHead = &body;
	GetMapElement(target).ubTerrainID = FLAT_GROUND; // sight asks what they stand on
	gGameExternalOptions.fAllowTacticalMilitiaCommand = TRUE;
	// The merc sees far, but a voice does not carry that far.
	gGameExternalOptions.ubStraightSightRange = 13;
	TacticalActorVisibility::initializeRanges();
	gGameExternalOptions.ubStraightSightRange = 2;
	const auto light = [](INT8 percent) {
		std::fill(std::begin(gGameExternalOptions.ubBrightnessVisionMod), std::end(gGameExternalOptions.ubBrightnessVisionMod), percent);
	};
	const auto asked = [&](CoopSquadReason reason) {
		commands.given.clear();
		CoopBookWriter bytes;
		WriteCoopExchangeOrder(bytes, {ids[0], GetJa2TacticalEntityId(militia)});
		CoopBookOrder order;
		order.bytes = bytes.bytes();
		const CoopBookAnswer answer = AskDedicatedCoopMilitia(view, order);
		return answer.outcome == CoopBookOutcome::Refused && answer.detail == static_cast<std::uint32_t>(reason);
	};
	light(0);
	CHECK(asked(CoopSquadReason::NoAnswer) && commands.given.empty(), "in the dark nobody hears them");
	light(100);
	CHECK(asked(CoopSquadReason::TooFar) && sentTo(0) >= 0 && PythSpacesAway(sentTo(0), target) == 1, "too far away: the merc walks up first");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	CHECK(asked(CoopSquadReason::TooFar) && commands.given.empty(), "but not in turns");
	RestoreJa2TacticalTurnState(ACTIVE, OUR_TEAM, 0);
	militia.vitals().health() = OKLIFE - 1;
	CHECK(asked(CoopSquadReason::Speechless) && commands.given.empty(), "one on the ground says nothing");
	GetMapElement(target).pStructureHead = nullptr;

	gWorldItems.clear();
	guiNumWorldItems = 0;
	ShutDownPathAI();
	MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr;
	ReleaseWorldTileMap();
	std::printf("native co-op squad orders: %d failures\n", failures);
	return failures ? 1 : 0;
}
