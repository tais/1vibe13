// The co-op client's battle view on stock's world: what stands under the mouse and at
// people's feet is there for one picture only, and people go out of sight step by step.
#include "CoopClientBattleView.h"
#include "DedicatedCoopBattleView.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "Interface Control.h"
#include "Interface Cursors.h"
#include "Isometric Utils.h"
#include "MemMan.h"
#include "Overhead.h"
#include "Soldier Find.h"
#include "SoldierRepository.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "TacticalWorldAdapter.h"
#include "World Tile Map.h"
#include "opplist.h"
#include "random.h"
#include "tiledef.h"
#include "worlddef.h"
#include "worldman.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <utility>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = FALSE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (false)

constexpr TacticalEntityId Merc{1, 5}, Enemy{30, 8};
const INT32 MercGrid = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
const INT32 StepGrid = MercGrid + 1, EndGrid = MercGrid + 2, EnemyGrid = MercGrid + 4 * WORLD_COLS;

TacticalActorSnapshot Person(TacticalEntityId id, INT32 grid)
{
	TacticalActorSnapshot actor;
	actor.id = id;
	actor.team = id == Merc ? 0 : 1;
	actor.hostileToPlayerTeam = id != Merc;
	actor.profile = id == Merc ? 21 : 200;
	actor.grid = grid;
	actor.direction = 2;
	actor.stance = TacticalStance::Standing;
	actor.active = actor.inSector = true;
	actor.life = actor.maximumLife = 90;
	actor.breath = actor.maximumBreath = 100;
	actor.actionPoints = 40;
	actor.presentation.flags = TacticalActorRenderPosePresent;
	actor.presentation.animationSurface = 0;
	actor.presentation.animationDirection = 2;
	actor.presentation.worldXQ8 = (grid % WORLD_COLS * 10 + 5) * 256;
	actor.presentation.worldYQ8 = (grid / WORLD_COLS * 10 + 5) * 256;
	return actor;
}

TacticalWorldSnapshot World(std::uint64_t generation, std::uint8_t team, std::vector<TacticalActorSnapshot> actors)
{
	TacticalSectorSnapshot sector{9, 10, 0, true};
	CHECK(AssignTacticalMapAssetKey(sector.mapAssetKey, "A9.dat"), "the map has a name");
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(generation, {static_cast<std::uint16_t>(WORLD_COLS), static_cast<std::uint16_t>(WORLD_ROWS)},
		sector, TacticalTurnSnapshot{true, true, team, 1}, std::move(actors), snapshot) == TacticalSnapshotCreateError::None,
		"the world is a valid snapshot");
	return snapshot;
}

void Stand(TacticalEntityId id, INT32 grid)
{
	TacticalActor& actor = *GetJa2SoldierRepository().resolve(id.slot);
	actor.identity().id() = SoldierID{id.slot};
	actor.identity().incarnation() = id.incarnation;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = id == Merc ? 0 : 1;
	actor.position().gridNo() = grid;
	actor.awareness().setVisibilityAndRendered(1);
}

const LEVELNODE* Find(const LEVELNODE* node, UINT16 index)
{
	while (node && node->usIndex != index) node = node->pNext;
	return node;
}
unsigned Marks()
{
	unsigned count = 0;
	for (const INT32 grid : {MercGrid, StepGrid, EndGrid, EnemyGrid})
		for (const LEVELNODE* node : {gpWorldLevelData[grid].pObjectHead, gpWorldLevelData[grid].pTopmostHead,
				gpWorldLevelData[grid].pRoofHead, gpWorldLevelData[grid].pOnRoofHead})
			for (; node; node = node->pNext) ++count;
	return count;
}

// A small tile set: only the footprints need a type, stock removes them by it.
void Footprints()
{
	gTileTypeStartIndex[FOOTPRINTS] = FOOTPRINTS1;
	giNumberOfTiles = NUMBEROFTILES;
	giNumberOfTileTypes = NUMBEROFTILETYPES;
	for (int index = FOOTPRINTS1; index < FOOTPRINTS1 + 80 && index < NUMBEROFTILES; ++index)
		gTileDatabase[index].fType = FOOTPRINTS;
}

CoopClientBattlePointer Walk(std::uint64_t generation)
{
	CoopClientBattlePointer pointer;
	pointer.worldGeneration = generation;
	pointer.selected = Merc;
	pointer.hovered = Enemy;
	pointer.ring = CoopClientRing::Other;
	pointer.cursor = CONFIRM_MOVE_WALK_UICURSOR;
	pointer.grid = EndGrid;
	pointer.path = true;
	pointer.answer.actionGrid = StepGrid;
	pointer.answer.steps = {{MercGrid, 3, 11, 2}, {StepGrid, 3, 11, 2}};
	return pointer;
}

void MarksStandForOnePicture()
{
	const TacticalWorldSnapshot ours = World(7, 0, {Person(Merc, MercGrid), Person(Enemy, EnemyGrid)});
	TacticalWorldSnapshot fading;
	CHECK(!AddCoopClientLeavingPeople(ours, fading), "whoever stands there at first is simply there");
	Stand(Merc, MercGrid);
	Stand(Enemy, EnemyGrid);
	CoopClientBattlePeopleChanged();
	const auto team = GetJa2TacticalCurrentTeam();
	gfUIHandleSelectionAboveGuy = FALSE;
	gsSelectedGuy = NOBODY;
	gfUIDisplayActionPointsBlack = FALSE;

	(void)ShowCoopClientBattlePointer(Walk(7));
	ShowCoopClientBattleTileNumber(12, true);
	BeginCoopClientBattleWorld(ours, Merc, false);
	CHECK(gpWorldLevelData[MercGrid].pObjectHead && gpWorldLevelData[StepGrid].pObjectHead &&
		!gpWorldLevelData[EndGrid].pObjectHead, "the footprints lie on the server's steps and nowhere else");
	CHECK(Find(gpWorldLevelData[EnemyGrid].pObjectHead, GOODRING1), "the person under the mouse has stock's ring");
	CHECK(Find(gpWorldLevelData[EndGrid].pTopmostHead, GOODWALK1), "the confirmed walk has stock's picture on its tile");
	const LEVELNODE* const number = Find(gpWorldLevelData[EndGrid].pTopmostHead, MOCKFLOOR1);
	CHECK(number && (number->uiFlags & LEVELNODE_DISPLAY_AP) && number->uiAPCost == 12, "its price stands on the tile");
	CHECK(Find(gpWorldLevelData[StepGrid].pTopmostHead, FIRSTPOINTERS2), "the tile the merc acts from is marked");
	CHECK(gfUIHandleSelectionAboveGuy && gsSelectedGuy == SoldierID{Enemy.slot} && gfUIDisplayActionPointsBlack,
		"stock finds the person under the mouse");
	EndCoopClientBattleWorld();
	CHECK(Marks() == 0, "the world is as it was after the picture");
	CHECK(!gfUIHandleSelectionAboveGuy && gsSelectedGuy == NOBODY && !gfUIDisplayActionPointsBlack &&
		GetJa2TacticalCurrentTeam() == team, "and so is what stock remembers");
	EndCoopClientBattleWorld();
	CHECK(Marks() == 0, "taking it down twice does nothing");

	// The next picture has no price yet: no number, and never the last one.
	(void)ShowCoopClientBattlePointer(Walk(7));
	BeginCoopClientBattleWorld(ours, Merc, false);
	CHECK(!Find(gpWorldLevelData[EndGrid].pTopmostHead, MOCKFLOOR1), "a price holds for one picture");
	BeginCoopClientBattleWorld(ours, Merc, false);
	EndCoopClientBattleWorld();
	CHECK(Marks() == 0, "a picture that was not finished leaves nothing behind");

	const TacticalWorldSnapshot theirs = World(7, 1, {Person(Merc, MercGrid), Person(Enemy, EnemyGrid)});
	(void)ShowCoopClientBattlePointer(Walk(7));
	BeginCoopClientBattleWorld(theirs, Merc, false);
	CHECK(!gpWorldLevelData[EnemyGrid].pObjectHead, "no ring in the enemy's turn");
	EndCoopClientBattleWorld();

	// Stock's other set of marks, for whoever likes them raised.
	gGameSettings.fOptions[TOPTION_3D_CURSOR] = TRUE;
	(void)ShowCoopClientBattlePointer(Walk(7));
	BeginCoopClientBattleWorld(ours, Merc, false);
	CHECK(Find(gpWorldLevelData[StepGrid].pTopmostHead, FIRSTPOINTERS13) &&
		!Find(gpWorldLevelData[StepGrid].pTopmostHead, FIRSTPOINTERS2), "the player's option chooses the marks");
	EndCoopClientBattleWorld();
	CoopClientBattlePointer nowhere = Walk(7);
	nowhere.cursor = CANNOT_MOVE_UICURSOR;
	nowhere.path = false;
	(void)ShowCoopClientBattlePointer(nowhere);
	BeginCoopClientBattleWorld(ours, Merc, false);
	CHECK(Find(gpWorldLevelData[EndGrid].pTopmostHead, BADMARKER1) &&
		Find(gpWorldLevelData[EndGrid].pTopmostHead, FIRSTPOINTERS13), "the cross stands in its raised frame");
	EndCoopClientBattleWorld();
	CHECK(Marks() == 0, "and those go as well");
	gGameSettings.fOptions[TOPTION_3D_CURSOR] = FALSE;

	(void)ShowCoopClientBattlePointer(Walk(6));
	BeginCoopClientBattleWorld(ours, Merc, false);
	CHECK(Marks() == 0, "the mouse of another world marks nothing");
	EndCoopClientBattleWorld();
}

void PeopleFadeOut()
{
	TacticalWorldSnapshot fading;
	TacticalActorSnapshot dead = Person(Enemy, EnemyGrid);
	const TacticalWorldSnapshot alone = World(7, 0, {Person(Merc, MercGrid)});
	CHECK(AddCoopClientLeavingPeople(alone, fading) && fading.find(Enemy) && fading.find(Merc),
		"somebody who goes out of sight is still drawn");
	Stand(Enemy, EnemyGrid);
	CoopClientBattlePeopleChanged();
	BeginCoopClientBattleWorld(alone, Merc, false);
	CHECK(GetJa2SoldierRepository().resolve(Enemy.slot)->renderState().fadeMode() == 1, "and fades");
	EndCoopClientBattleWorld();
	std::this_thread::sleep_for(std::chrono::milliseconds(60 * CoopClientFadeDark + 100));
	CHECK(!AddCoopClientLeavingPeople(alone, fading), "after stock's twelve shades they are gone");

	const TacticalWorldSnapshot back = World(7, 0, {Person(Merc, MercGrid), Person(Enemy, EnemyGrid)});
	CHECK(!AddCoopClientLeavingPeople(back, fading), "back in sight nobody is drawn twice");
	dead.life = 0;
	CHECK(!AddCoopClientLeavingPeople(World(7, 0, {Person(Merc, MercGrid), dead}), fading) &&
		!AddCoopClientLeavingPeople(alone, fading), "the dead are the corpse's business");
	CHECK(!AddCoopClientLeavingPeople(World(8, 0, {Person(Merc, MercGrid)}), fading), "another world starts afresh");
	ResetCoopClientBattleView();
}

// What the server puts on the pages: the page as a player's book receives it.
std::vector<std::uint8_t> ServerPage(std::uint8_t number, bool pointer)
{
	using namespace CoopSession;
	CoopBookView view;
	view.tactical = true;
	view.worldGeneration = 7;
	view.player[0] = 1;
	CoopBookPublisher book;
	if (pointer) WriteDedicatedCoopBattlePointer(view, book);
	else WriteDedicatedCoopBattlePeople(view, book);
	std::vector<std::uint8_t> bytes;
	TransportPeer line;
	line.value = 3;
	book.flush(line, 9, [&](const std::uint8_t* wire, std::size_t size) {
		CoopBookPage page;
		if (DecodeCoopBookPage(wire, size, page) && page.chapter == CoopBookChapter::BattleView && page.number == number)
			bytes = page.bytes;
		return true;
	});
	return bytes;
}

void OnlyWhomTheSideSees()
{
	using namespace CoopSession;
	Stand(Merc, MercGrid);
	Stand(Enemy, EnemyGrid);
	TacticalActor& merc = *GetJa2SoldierRepository().resolve(Merc.slot);
	TacticalActor& enemy = *GetJa2SoldierRepository().resolve(Enemy.slot);
	merc.vitals().health() = merc.vitals().maximumHealth() = 90;
	enemy.vitals().health() = enemy.vitals().maximumHealth() = 90;
	CHECK(AdoptJa2TacticalEntity(merc) && AdoptJa2TacticalEntity(enemy), "both have an identity");
	NotifyJa2TacticalWorldLoaded(7);
	gTacticalStatus.Team[gbPlayerNum].bFirstID = SoldierID{0};
	gTacticalStatus.Team[gbPlayerNum].bLastID = SoldierID{18};
	gGameExternalOptions.usTurnsToUncover = 5;

	gbPublicOpplist[gbPlayerNum][Enemy.slot] = HEARD_THIS_TURN;
	CoopBattlePeople page;
	CHECK(ReadCoopBattlePeople(ServerPage(0, false), page) && page.worldGeneration == 7 && page.people.size() == 1 &&
		page.people[0].slot == Merc.slot, "an enemy who is only heard is on no page");

	gbPublicOpplist[gbPlayerNum][Enemy.slot] = SEEN_CURRENTLY;
	merc.awareness().opponentKnowledge()[Enemy.slot] = NOT_HEARD_OR_SEEN;
	CHECK(ReadCoopBattlePeople(ServerPage(0, false), page) && page.people.size() == 2 && page.people[1].slot == Enemy.slot &&
		page.people[1].incarnation == Enemy.incarnation && !page.people[1].seenByWatcher(Merc.slot),
		"one the side sees is, with who of them does not");
	CHECK(page.people[1].roles.empty(), "nobody knows a role that was not watched for long enough");
	merc.awareness().opponentKnowledge()[Enemy.slot] = SEEN_CURRENTLY;
	CHECK(ReadCoopBattlePeople(ServerPage(0, false), page) && page.people.size() == 2 &&
		page.people[1].seenByWatcher(Merc.slot), "and who does");

	// The answer behind a preview: about the merc's own question, and never about the unseen.
	PeerIdentity player{};
	player[0] = 1;
	CoopTacticalPreviewResult asked;
	asked.request.requestId = 12;
	asked.request.shooter = Merc;
	asked.request.target = Enemy;
	asked.request.destination = -1;
	asked.request.kind = CoopTacticalPreviewKind::AimedFire;
	gbPublicOpplist[gbPlayerNum][Enemy.slot] = HEARD_THIS_TURN;
	RememberDedicatedCoopPointer(player, asked);
	CoopBattlePointer answer;
	CHECK(ReadCoopBattlePointer(ServerPage(CoopBattlePointerPage, true), answer) && answer.requestId == 12 &&
		answer.flags == 0 && answer.steps.empty(), "a lost target gets an answer that says nothing");
	asked.request.requestId = 13;
	asked.outcome = CoopTacticalPreviewOutcome::NotYours;
	RememberDedicatedCoopPointer(player, asked);
	CHECK(ReadCoopBattlePointer(ServerPage(CoopBattlePointerPage, true), answer) && answer.requestId == 13 &&
		answer.flags == 0, "nor does the question about the other player's merc");

	// Off the battlefield the answer is over, also for the next battle.
	CoopBookView away;
	away.player = player;
	CoopBookPublisher book;
	WriteDedicatedCoopBattlePointer(away, book);
	CHECK(!ReadCoopBattlePointer(ServerPage(CoopBattlePointerPage, true), answer), "an old answer does not come back");
}
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"native runtime starts");
	CHECK(InitializeMemoryManager() && AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "native world allocates");
	if (failures) return 1;
	GetJa2SoldierRepository().initializeSlots();
	gbPlayerNum = 0;
	Footprints();
	MarksStandForOnePicture();
	PeopleFadeOut();
	OnlyWhomTheSideSees();
	std::printf("native co-op battle view: %s\n", failures ? "FAILED" : "passed");
	return failures ? 1 : 0;
}
