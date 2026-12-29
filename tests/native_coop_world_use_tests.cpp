// The server's side of the use of the world around a merc against stock's own rules, in a
// data-free loaded world: whose merc it is, whose turn it is, which questions stand open for
// whom, what ends them, and that no box ever opens here.
#include "DedicatedCoopWorldUse.h"

#include "DedicatedCoopPlayerPause.h"

#include "Animation Control.h"
#include "Animation Data.h"
#include "Campaign Types.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Isometric Utils.h"
#include "Interface Panels.h"
#include "Item Types.h"
#include "Items.h"
#include "MemMan.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorInteractions.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "Game Clock.h"
#include "Structure Wrap.h"
#include "TileDat.h"
#include "World Tile Map.h"
#include "WorldDat.h"
#include "connect.h"
#include "random.h"
#include "renderworld.h"
#include "soldier profile type.h"
#include "strategic.h"
#include "strategicmap.h"
#include "structure.h"
#include "tiledef.h"
#include "worlddef.h"
#include "worldman.h"
#include "native_message_lines.h"

#include <Engine/Core/SimulationRandom.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
extern BOOLEAN gfInMsgBox;
extern UINT16 gubAnimSurfaceIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern UINT16 gubAnimSurfaceItemSubIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : "");
	std::exit(1);
}

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

constexpr UINT16 KnifeItem = 900, CoinItem = 901, KitItem = 902, BloodItem = 903;

INT32 Middle() { return (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2; }

TacticalActor& Person(std::uint16_t slot, INT32 grid, INT8 team)
{
	TacticalActor& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{slot};
	actor.identity().incarnation() = 101u + slot;
	actor.identity().profile() = NO_PROFILE;
	actor.identity().bodyType() = REGMALE;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = team;
	actor.roster().side() = team == ENEMY_TEAM ? 1 : 0;
	actor.assignment().current() = FIRST_SQUAD;
	actor.deployment().sectorX() = 9;
	actor.deployment().sectorY() = 9;
	actor.deployment().sectorZ() = 0;
	actor.position().gridNo() = grid;
	actor.position().level() = FIRST_LEVEL;
	actor.position().direction() = SOUTH;
	actor.pathing().desiredDirection() = SOUTH;
	actor.animationPlayback().state() = CROUCHING;
	actor.awareness().visibility() = 1;
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.actionPoints().current() = 60;
	CHECK(AdoptJa2TacticalEntity(actor), "a person of the fixture is known");
	return actor;
}

void Put(OBJECTTYPE& object, UINT16 item)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = 1;
	object.objectStack.resize(1);
	object[0]->data.objectStatus = 80;
}

template <class Value>
CoopBookOrder Order(std::uint16_t kind, void (*write)(CoopBookWriter&, const Value&), const Value& value)
{
	CoopBookWriter writer;
	write(writer, value);
	CoopBookOrder order;
	order.kind = kind;
	order.bytes = writer.bytes();
	return order;
}
CoopBookOrder Tile(std::uint16_t kind, const CoopUseTile& tile) { return Order<CoopUseTile>(kind, &WriteCoopUseTile, tile); }
CoopBookOrder Somebody(std::uint16_t kind, const CoopUsePerson& person) { return Order<CoopUsePerson>(kind, &WriteCoopUsePerson, person); }

std::uint32_t Why(CoopUseReason reason) { return static_cast<std::uint32_t>(reason); }
bool Refuses(const CoopBookAnswer& answer, CoopUseReason reason)
{
	return answer.outcome == CoopBookOutcome::Refused && answer.detail == Why(reason);
}

// One player's pages as they went out.
struct Pages
{
	CoopBookPublisher book;
	std::map<std::uint8_t, std::vector<std::uint8_t>> pages;
	std::uint32_t peer = 1;
	CoopUseQuestions questions;
	CoopUsePlaces places;
	void write(const CoopBookView& view)
	{
		WriteDedicatedCoopWorldUse(view, book);
		book.flush(TransportPeer{}, 1, [&](const std::uint8_t* bytes, std::size_t size) {
			CoopBookPage page;
			if (DecodeCoopBookPage(bytes, size, page)) pages[page.number] = page.bytes;
			return true;
		});
		questions = {};
		places = {};
		if (!pages[CoopWorldUsePage::Questions].empty())
			CHECK(ReadCoopUseQuestions(pages[CoopWorldUsePage::Questions], questions), "the page of questions is whole");
		if (!pages[CoopWorldUsePage::Places].empty())
			CHECK(ReadCoopUsePlaces(pages[CoopWorldUsePage::Places], places), "the page of places is whole");
	}
};

void Turn(UINT8 team) { RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, team, 0); }
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261226) == GameSimulationRandomInstallError::None, "the fixture has its random numbers");
	GameContext& game = GetGameContext();
	if (!game.beginInitialization() || !game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) || !game.markRunning())
	{
		std::puts("FAIL the runtime starts");
		return 1;
	}
	GetJa2SoldierRepository().initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "the map exists");
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	Turn(OUR_TEAM);
	DedicatedServerOptions coop;
	coop.enabled = true;
	coop.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(coop);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	gGameOptions.fNewTraitSystem = FALSE;
	gMAXITEMS_READ = BloodItem + 1;
	Item[KnifeItem].usItemClass = Item[CoinItem].usItemClass = Item[BloodItem].usItemClass = IC_MISC;
	Item[KnifeItem].ubPerPocket = Item[CoinItem].ubPerPocket = 1;
	Item[KnifeItem].ubCursor = Item[CoinItem].ubCursor = INVALIDCURS;
	Item[KitItem].usItemClass = IC_MEDKIT;
	Item[KitItem].usItemFlag2 = ITEM_medicalkit;
	Item[BloodItem].usItemFlag = BLOOD_BAG;
	for (int team = 0; team < MAXTEAMS; ++team)
	{
		gTacticalStatus.Team[team].bFirstID = SoldierID{1};
		gTacticalStatus.Team[team].bLastID = SoldierID{0};
	}
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	gusSelectedSoldier = NOBODY;

	TacticalActor& ivan = Person(0, Middle(), OUR_TEAM);
	TacticalActor& fox = Person(1, Middle() + 20, OUR_TEAM);
	TacticalActor& guard = Person(30, Middle() + 1, ENEMY_TEAM);
	const TacticalEntityId ivanId = GetJa2TacticalEntityId(ivan), foxId = GetJa2TacticalEntityId(fox), guardId = GetJa2TacticalEntityId(guard);

	// Two players, a merc each.
	CoopBookView one, two;
	one.tactical = two.tactical = true;
	one.worldGeneration = two.worldGeneration = CaptureJa2TacticalWorld().worldGeneration;
	one.mercs = {ivanId};
	two.mercs = {foxId};
	Pages first, second;

	// Whose merc, whose turn, and which tile.
	const auto place = [&](const CoopUseTile& use) { return UseDedicatedCoopPlace(one, Tile(CoopWorldUseOrder::Place, use)); };
	CHECK(Refuses(place({foxId, Middle(), 0, false}), CoopUseReason::Unavailable), "the other player's merc uses nothing for this one");
	CHECK(place({ivanId, WORLD_MAX + 5, 0, false}).outcome == CoopBookOutcome::Invalid, "a tile off the map");
	CHECK(Refuses(place({ivanId, Middle() + 3, 0, false}), CoopUseReason::NothingThere), "no computer stands there");
	Put(ivan.inventory()[HANDPOS], KitItem);
	Item[KitItem].ubCursor = AIDCURS;
	CHECK(place({ivanId, Middle() + 3, 0, false}).outcome == CoopBookOutcome::Stale, "a hand that holds first aid is not free");
	ivan.inventory()[HANDPOS].initialize();
	Turn(ENEMY_TEAM);
	CHECK(place({ivanId, Middle() + 3, 0, false}).outcome == CoopBookOutcome::NotNow &&
		SearchDedicatedCoopTile(one, Tile(CoopWorldUseOrder::Search, {ivanId, Middle() + 3, 0, false})).outcome == CoopBookOutcome::NotNow &&
		RunDedicatedCoopJump(one, Tile(CoopWorldUseOrder::Jump, {ivanId, Middle() + 2, 0, false})).outcome == CoopBookOutcome::NotNow &&
		RunDedicatedCoopSteal(one, Somebody(CoopWorldUseOrder::Steal, {ivanId, guardId, 0})).outcome == CoopBookOutcome::NotNow,
		"nothing in the enemy's turn");
	Turn(OUR_TEAM);
	ivan.vitals().health() = OKLIFE - 1;
	CHECK(Refuses(place({ivanId, Middle() + 3, 0, false}), CoopUseReason::Unavailable), "whoever is down uses nothing");
	ivan.vitals().health() = 100;

	// The moment is every other order's: nothing under way, no box open to both, a game that
	// runs, and a merc who is there to fight.
	const auto idle = [&] { return Refuses(place({ivanId, Middle() + 3, 0, false}), CoopUseReason::NothingThere); };
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 1);
	CHECK(place({ivanId, Middle() + 3, 0, false}).outcome == CoopBookOutcome::NotNow, "not while a shot is under way");
	Turn(OUR_TEAM);
	CHECK(idle(), "but after it");
	gTacticalStatus.fAutoBandageMode = TRUE;
	CHECK(place({ivanId, Middle() + 3, 0, false}).outcome == CoopBookOutcome::NotNow, "not while the squad bandages itself");
	gTacticalStatus.fAutoBandageMode = FALSE;
	CHECK(BeginDedicatedCoopPlayerPause(PeerIdentity{}, L"One") &&
		place({ivanId, Middle() + 3, 0, false}).outcome == CoopBookOutcome::NotNow, "not while a player has paused the game");
	EndDedicatedCoopPlayerPause("the test goes on");
	ivan.assignment().current() = DOCTOR;
	CHECK(Refuses(place({ivanId, Middle() + 3, 0, false}), CoopUseReason::Unavailable), "a doctor at work is not on the field");
	ivan.assignment().current() = FIRST_SQUAD;
	CHECK(idle(), "and back in the squad is");
	CHECK(Refuses(SearchDedicatedCoopTile(one, Tile(CoopWorldUseOrder::Search, {ivanId, Middle() + 3, 1, false})), CoopUseReason::NotPossible),
		"no hand reaches the roof");
	CHECK(Refuses(RunDedicatedCoopJump(one, Tile(CoopWorldUseOrder::Jump, {ivanId, Middle() + 9, 0, true})), CoopUseReason::NotPossible),
		"nobody jumps nine tiles");

	// The pockets: whom the hand may go for.
	const auto steal = [&](const TacticalEntityId& victim) {
		return RunDedicatedCoopSteal(one, Somebody(CoopWorldUseOrder::Steal, {ivanId, victim, 0}));
	};
	gGameExternalOptions.fAccessOtherMercInventories = FALSE;
	CHECK(Refuses(steal(foxId), CoopUseReason::Unavailable), "a team mate's pockets are shut where stock shuts them");
	gGameExternalOptions.fAccessOtherMercInventories = TRUE;
	CHECK(Refuses(steal(foxId), CoopUseReason::Theirs), "and the other player's merc is theirs");
	guard.awareness().visibility() = -1;
	CHECK(Refuses(steal(guardId), CoopUseReason::Unavailable), "nobody hears whether somebody unseen is there");
	INT32 from = NOWHERE, cost = 0;
	CHECK(!PriceDedicatedCoopWorldUse(ivan, CoopPointerAsk::Steal, guard.position().gridNo(), from, cost), "nor by the price");
	guard.awareness().visibility() = 1;
	CHECK(!PriceDedicatedCoopWorldUse(ivan, CoopPointerAsk::Place, Middle() + 3, from, cost) &&
		!PriceDedicatedCoopWorldUse(ivan, CoopPointerAsk::Exchange, guard.position().gridNo(), from, cost) &&
		!PriceDedicatedCoopWorldUse(ivan, CoopPointerAsk::Pickup, Middle() + 3, from, cost), "no price for what cannot be done");

	// Stock's list of what the thief found: the question stands on the page of whoever
	// commands the thief, and nobody else's.
	Put(guard.inventory()[BIGPOCK1POS], KnifeItem);
	Put(guard.inventory()[BIGPOCK2POS], CoinItem);
	ITEM_POOL rows[2]{};
	rows[0].iItemIndex = BIGPOCK1POS;
	rows[0].pNext = &rows[1];
	rows[1].iItemIndex = BIGPOCK2POS;
	first.write(one);
	CHECK(first.questions.steals.empty() && first.questions.parleys.empty() && first.places.places.empty(), "nothing asked, nothing told");
	CHECK(first.places.mercs.size() == 1 && first.places.mercs[0].merc == ivanId && !first.places.disguised(ivanId), "but who the merc is");
	const auto rob = [&] {
		OfferDedicatedCoopStolenItems(ivan, guard, rows);
		first.write(one);
		second.write(two);
	};
	const auto take = [&](const CoopBookView& view, const CoopTakeStolen& taken) {
		return TakeDedicatedCoopStolen(view, Order<CoopTakeStolen>(CoopWorldUseOrder::TakeStolen, &WriteCoopTakeStolen, taken)).outcome;
	};
	rob();
	CHECK(first.questions.steals.size() == 1 && first.questions.steals[0].thief == ivanId && first.questions.steals[0].victim == guardId &&
		first.questions.steals[0].items.size() == 2 && first.questions.steals[0].items[0].item == KnifeItem &&
		first.questions.steals[0].items[0].status == 80 && first.questions.steals[0].items[1].slot == BIGPOCK2POS, "the thief's player sees both things");
	CHECK(second.questions.steals.empty(), "the other player does not");
	std::uint32_t number = first.questions.steals[0].number;
	CHECK(take(two, {ivanId, number, {}}) == CoopBookOutcome::Refused, "and cannot answer");
	CHECK(take(one, {ivanId, number + 1, {}}) == CoopBookOutcome::Stale, "another list is not this one");
	CHECK(take(one, {ivanId, number, {HANDPOS}}) == CoopBookOutcome::Invalid, "what the list does not have cannot be taken");
	first.write(one);
	CHECK(first.questions.steals.size() == 1, "a wrong answer leaves the question open");

	// That player drops out while the list is open: the merc is lent, and the question with it.
	CoopBookView lent = two;
	lent.mercs.push_back(ivanId);
	Pages lender;
	lender.write(lent);
	CHECK(lender.questions.steals.size() == 1 && lender.questions.steals[0].number == number, "whoever has the merc now sees the list");
	CHECK(take(lent, {ivanId, number, {}}) == CoopBookOutcome::Applied, "and may let go");
	first.write(one);
	CHECK(first.questions.steals.empty() && take(one, {ivanId, number, {}}) == CoopBookOutcome::Stale, "the first answer counts");
	CHECK(guard.inventory()[BIGPOCK1POS].exists() && guard.inventory()[BIGPOCK2POS].exists(), "and nothing was taken");

	rob();
	CHECK(first.questions.steals.size() == 1 && first.questions.steals[0].number > number, "the next list has a new number");
	number = first.questions.steals[0].number;
	guard.position().gridNo() = Middle() + 3;
	CHECK(take(one, {ivanId, number, {BIGPOCK1POS}}) == CoopBookOutcome::Stale, "too late: the victim walked away");
	first.write(one);
	CHECK(first.questions.steals.empty() && guard.inventory()[BIGPOCK1POS].exists(), "the list is gone, the knife is not");
	guard.position().gridNo() = Middle() + 1;

	rob();
	number = first.questions.steals[0].number;
	Turn(ENEMY_TEAM);
	first.write(one);
	CHECK(first.questions.steals.empty() && take(one, {ivanId, number, {BIGPOCK1POS}}) == CoopBookOutcome::Stale, "the enemy's turn ends it too");
	Turn(OUR_TEAM);

	rob();
	number = first.questions.steals[0].number;
	guard.inventory()[BIGPOCK1POS].initialize();
	CHECK(take(one, {ivanId, number, {BIGPOCK1POS}}) == CoopBookOutcome::Stale, "what is not there any more cannot be taken");

	// The talk with somebody who can be captured.
	gSkillTraitValues.fCOTurncoats = FALSE;
	gGameExternalOptions.fPlayerCanAsktoSurrender = TRUE;
	gGameExternalOptions.fEnemyCanSurrender = TRUE;
	const auto reply = [&](const CoopBookView& view, const CoopParleyAnswer& answered) {
		return AnswerDedicatedCoopParley(view, Order<CoopParleyAnswer>(CoopWorldUseOrder::Parley, &WriteCoopParleyAnswer, answered)).outcome;
	};
	OfferDedicatedCoopParley(ivan, guard);
	first.write(one);
	second.write(two);
	CHECK(first.questions.parleys.size() == 1 && first.questions.parleys[0].about == CoopParley::Surrender &&
		first.questions.parleys[0].target == guardId && (first.questions.parleys[0].buttons & CoopParleyDemand) &&
		(first.questions.parleys[0].buttons & CoopParleyGiveUp) && !(first.questions.parleys[0].buttons & CoopParleyRecruit),
		"stock's four buttons, as stock names them");
	CHECK(second.questions.parleys.empty(), "for one player");
	number = first.questions.parleys[0].number;
	CHECK(reply(two, {ivanId, number, 1}) == CoopBookOutcome::Refused && reply(one, {ivanId, number + 1, 1}) == CoopBookOutcome::Stale,
		"who has not the merc or not the question answers nothing");
	CHECK(reply(one, {ivanId, number, 0}) == CoopBookOutcome::Applied, "the box is closed");
	first.write(one);
	CHECK(first.questions.parleys.empty() && reply(one, {ivanId, number, 1}) == CoopBookOutcome::Stale, "and stays closed");
	CHECK(!(guard.featureFlags().primaryFlags() & SOLDIER_POW), "nobody gave up");
	OfferDedicatedCoopParley(ivan, guard);
	first.write(one);
	number = first.questions.parleys.empty() ? 0 : first.questions.parleys[0].number;
	guard.vitals().health() = 0;
	CHECK(number && reply(one, {ivanId, number, 1}) == CoopBookOutcome::Stale, "too late: the enemy is dead");
	guard.vitals().health() = 100;
	first.write(one);

	// The question before a surgery comes back with the answer; asking binds nobody.
	gGameOptions.fNewTraitSystem = TRUE;
	gSkillTraitValues.ubDONumberTraitsNeededForSurgery = 0;
	gSkillTraitValues.ubDOSurgeryHealPercentBase = 40;
	gSkillTraitValues.ubDOSurgeryHealPercentOnTop = 0;
	gSkillTraitValues.ubDOSurgeryHealPercentBloodbag = 20;
	fox.position().gridNo() = Middle() - 1;
	const auto aid = [&](std::uint8_t choice) { return RunDedicatedCoopAid(one, Somebody(CoopWorldUseOrder::Aid, {ivanId, foxId, choice})); };
	CHECK(Refuses(aid(CoopSurgeryAsk), CoopUseReason::NotPossible), "no first aid with an empty hand");
	Put(ivan.inventory()[HANDPOS], KitItem);
	fox.vitals().healableInjury() = 2000;
	CoopBookAnswer answer = aid(CoopSurgeryAsk);
	CHECK(answer.outcome == CoopBookOutcome::Applied && CoopSurgeryQuestionOf(answer.detail) == CoopSurgeryQuestion::YesNo &&
		!CoopSurgeryBleeds(answer.detail) && CoopSurgeryHeals(answer.detail) == 8, "stock's question and what it heals");
	Put(ivan.inventory()[BIGPOCK3POS], BloodItem);
	fox.vitals().bleeding() = 10;
	answer = aid(CoopSurgeryAsk);
	CHECK(CoopSurgeryQuestionOf(answer.detail) == CoopSurgeryQuestion::WithBlood && CoopSurgeryBleeds(answer.detail) &&
		CoopSurgeryHeals(answer.detail) == 8 && CoopSurgeryHealsWithBlood(answer.detail) == 12, "with a blood bag it heals more");
	CHECK(!DedicatedCoopSurgeryAgreed(ivan, fox) && ivan.inventory()[BIGPOCK3POS].exists(), "a question agrees to nothing");
	fox.vitals().bleeding() = 0;
	fox.vitals().healableInjury() = 0;
	CHECK(aid(CoopSurgeryWithBlood).outcome == CoopBookOutcome::Stale && aid(CoopSurgeryYes).outcome == CoopBookOutcome::Stale &&
		ivan.inventory()[BIGPOCK3POS].exists(), "too late: somebody else has healed them, and the bag is still there");
	CHECK(Refuses(aid(CoopSurgeryNo), CoopUseReason::NoNeed), "and there is nothing left to bandage");
	gGameOptions.fNewTraitSystem = FALSE;

	// The function menu and stock's Esc.
	const auto function = [&](std::uint8_t which) {
		return RunDedicatedCoopFunction(one, Order<CoopUseChoice>(CoopWorldUseOrder::Function, &WriteCoopUseChoice, {ivanId, which}));
	};
	CHECK(Refuses(function(static_cast<std::uint8_t>(CoopUseFunction::Canteens)), CoopUseReason::EnemyNear) &&
		Refuses(function(static_cast<std::uint8_t>(CoopUseFunction::ImproveGear)), CoopUseReason::EnemyNear), "not in the middle of a battle");
	for (const CoopUseFunction militia : {CoopUseFunction::MilitiaDrop, CoopUseFunction::MilitiaPickUp})
	{
		gGameExternalOptions.fMilitiaUseSectorInventory = FALSE;
		CHECK(Refuses(function(static_cast<std::uint8_t>(militia)), CoopUseReason::NotPossible), "the militia have no such orders here");
		gGameExternalOptions.fMilitiaUseSectorInventory = TRUE;
		CHECK(Refuses(function(static_cast<std::uint8_t>(militia)), CoopUseReason::EnemyNear), "stock does nothing in a battle, and the player hears so");
	}
	gGameExternalOptions.fMilitiaUseSectorInventory = FALSE;
	CHECK(Refuses(function(static_cast<std::uint8_t>(CoopUseFunction::TestDisguise)), CoopUseReason::NotPossible), "no disguise to test");
	CHECK(function(3).outcome == CoopBookOutcome::Invalid && function(99).outcome == CoopBookOutcome::Invalid, "stock's unused button does nothing");
	CHECK(PutDedicatedCoopAway(one, Order<CoopUseChoice>(CoopWorldUseOrder::PutAway, &WriteCoopUseChoice, {ivanId, 0})).outcome ==
		CoopBookOutcome::Applied, "Esc with nothing raised is no fault");
	CHECK(Refuses(AskDedicatedCoopRange(one, Order<CoopUseRange>(CoopWorldUseOrder::Range, &WriteCoopUseRange, {{foxId, Middle(), 0, false}, {}})),
		CoopUseReason::Unavailable), "how far it is, only from one's own merc");
	CHECK(gusSelectedSoldier == NOBODY, "the server has no selected merc afterwards either");

	// Stock's talk itself leaves the question behind instead of its box.
	(void)TacticalActorInteractions::startConversation(ivan, guard, false);
	first.write(one);
	CHECK(first.questions.parleys.size() == 1 && first.questions.parleys[0].merc == ivanId, "a word to an enemy asks the player");
	CHECK(!gfInMsgBox, "no box opened on the server");

	// What an order sets going. From here on there is ground to walk on, people are found on
	// their tiles, and stock's animations have a picture.
	NativeMessageLines lines;
	CHECK(lines.start(), "stock's lines can be written");
	gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
	if (!gubWorldMovementCosts) return 1;
	std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	CHECK(InitPathAI(), "stock looks for ways");
	gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = FALSE;
	APBPConstants[AP_MAXIMUM] = 100;
	APBPConstants[AP_MIN_LIMIT] = -100;
	APBPConstants[AP_MOVEMENT_FLAT] = 4;
	APBPConstants[AP_GET_WOUNDED_DIVISOR] = 4;
	APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
	APBPConstants[AP_STEAL_ITEM] = 14;
	APBPConstants[AP_PICKUP_ITEM] = 8;
	APBPConstants[AP_JUMP_OVER] = 6;
	APBPConstants[AP_START_FIRST_AID] = 5;
	APBPConstants[AP_WATERTAP] = 20;
	static ETRLEObject frames[8]{};
	static SGPVObject picture{};
	picture.usNumberOfObjects = 8;
	picture.pETRLEObject = frames;
	static AnimationSurfaceType kept[NUMANIMATIONSURFACETYPES];
	for (int index = 0; index < NUMANIMATIONSURFACETYPES; ++index)
	{
		AnimationSurfaceType& surface = gAnimSurfaceDatabase[index];
		kept[index] = surface;
		surface.hVideoObject = &picture;
		surface.uiNumDirections = 8;
		surface.uiNumFramesPerDir = 1;
		surface.bStructDataType = NO_STRUCT;
		surface.bProfile = -1;
	}
	for (int animation = 0; animation < NUMANIMATIONSTATES; ++animation)
	{
		gubAnimSurfaceIndex[REGMALE][animation] = 0;
		gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION;
	}
	static STRUCTURE bodies[3]{};
	const auto stands = [&](TacticalActor& who, STRUCTURE& body, INT32 tile) {
		if (GetMapElement(who.position().gridNo()).pStructureHead == &body) GetMapElement(who.position().gridNo()).pStructureHead = nullptr;
		who.position().gridNo() = tile;
		who.pathing().destinationGrid() = who.pathing().finalDestinationGrid() = tile;
		who.pathing().pathIndex() = who.pathing().pathSize() = 0;
		who.pendingAction().clearAction();
		who.animationIntent().clearPendingAnimations();
		who.animationActivity().reset();
		who.animationPlayback().state() = STANDING;
		who.animationPlayback().surface() = 0;
		who.movement().mode() = WALKING;
		who.actionPoints().current() = 90;
		who.morale().morale() = 60;
		body.fFlags = STRUCTURE_PERSON;
		body.usStructureID = who.identity().id().i;
		body.sGridNo = tile;
		GetMapElement(tile).pStructureHead = &body;
	};
	// Back to a quiet moment, everybody at ease on a tile of their own.
	const auto quiet = [&](INT32 guardTile, INT32 foxTile) {
		UnLockPauseState();
		UnPauseGame();
		Turn(OUR_TEAM);
		stands(ivan, bodies[0], Middle());
		stands(fox, bodies[1], foxTile);
		stands(guard, bodies[2], guardTile);
		ivan.inventory()[HANDPOS].initialize();
	};
	// Stock locks the interface of the selected merc for what they do. On the server that
	// would stop the clock, and every save with it.
	const auto unlocked = [] { return !PauseStateLocked() && !GamePaused(); };

	quiet(Middle() + 1, Middle() + 20);
	CHECK(WhoIsThere2(Middle() + 1, 0) == guard.identity().id(), "the guard is found on their tile");
	CHECK(PriceDedicatedCoopWorldUse(ivan, CoopPointerAsk::Steal, Middle() + 1, from, cost) && from == Middle() && cost >= 14,
		"what a theft costs from beside them");
	const INT32 beside = cost;
	guard.awareness().visibility() = -1;
	CHECK(!PriceDedicatedCoopWorldUse(ivan, CoopPointerAsk::Steal, Middle() + 1, from, cost), "nobody hears by the price that somebody unseen is there");
	guard.awareness().visibility() = 1;
	CHECK(steal(guardId).outcome == CoopBookOutcome::Applied && (ivan.animationPlayback().state() == STEAL_ITEM ||
		ivan.animationIntent().pendingAnimation() == STEAL_ITEM), "the thief beside the enemy reaches out");
	CHECK(unlocked() && gusSelectedSoldier == NOBODY, "and locks nothing on the server");

	quiet(Middle() + 5, Middle() + 20);
	CHECK(PriceDedicatedCoopWorldUse(ivan, CoopPointerAsk::Steal, Middle() + 5, from, cost) && PythSpacesAway(from, Middle() + 5) == 1 &&
		cost > beside, "from farther away the walk comes with it");
	CHECK(steal(guardId).outcome == CoopBookOutcome::Applied && ivan.pendingAction().action() == MERC_STEAL &&
		ivan.pendingAction().secondaryData() == Middle() + 5, "the thief walks up first");
	CHECK(unlocked(), "nor does the walk lock anything");
	quiet(Middle() + 5, Middle() + 20);
	ivan.actionPoints().current() = 10;
	CHECK(Refuses(steal(guardId), CoopUseReason::TooFewPoints) && ivan.pendingAction().action() == NO_PENDING_ACTION, "too tired to steal");

	quiet(Middle() + 5, Middle() + 20);
	const auto search = [&](INT32 tile) { return SearchDedicatedCoopTile(one, Tile(CoopWorldUseOrder::Search, {ivanId, tile, 0, false})); };
	ivan.morale().morale() = 10;
	CHECK(Refuses(search(Middle() + 3), CoopUseReason::SaidIt) && ivan.pendingAction().action() == NO_PENDING_ACTION, "in a bad mood nobody searches");
	ivan.morale().morale() = 60;
	CHECK(search(Middle() + 3).outcome == CoopBookOutcome::Applied && ivan.pendingAction().action() == MERC_PICKUPITEM &&
		ivan.pendingAction().primaryData() == NOTHING && ivan.pendingAction().quaternaryData() == Middle() + 3, "stock's search of the ground there");
	CHECK(unlocked(), "a search locks nothing either");

	quiet(Middle() + 5, Middle() + 20);
	const auto jump = [&](bool held) { return RunDedicatedCoopJump(one, Tile(CoopWorldUseOrder::Jump, {ivanId, Middle() + 2, 0, held})); };
	CHECK(Refuses(jump(false), CoopUseReason::NotPossible), "nothing to jump over, and stock's keys are not held");
	ivan.actionPoints().current() = 5;
	CHECK(Refuses(jump(true), CoopUseReason::TooFewPoints), "a jump has its price");
	ivan.actionPoints().current() = 90;
	CHECK(jump(true).outcome == CoopBookOutcome::Applied && ivan.animationIntent().pendingAnimation() == JUMP_OVER_BLOCKING_PERSON,
		"with the keys held they jump two tiles");
	CHECK(unlocked(), "a jump locks nothing");

	// First aid from beside the patient and from farther away.
	const auto bandage = [&] {
		Put(ivan.inventory()[HANDPOS], KitItem);
		ivan.statistics().medical() = 80;
		fox.vitals().health() = 60;
		fox.vitals().bleeding() = 20;
		return aid(CoopSurgeryAsk);
	};
	quiet(Middle() + 9, Middle() + 1);
	CHECK(bandage().outcome == CoopBookOutcome::Applied && ivan.service().hasPartner(), "the medic beside the patient begins");
	CHECK(unlocked(), "first aid locks nothing");
	ivan.service() = {};
	fox.service() = {};
	quiet(Middle() + 9, Middle() + 5);
	CHECK(bandage().outcome == CoopBookOutcome::Applied && ivan.pendingAction().action() == MERC_GIVEAID &&
		ivan.pendingAction().secondaryData() == Middle() + 5, "from farther away they walk up first");
	fox.vitals().bleeding() = 0;
	fox.vitals().health() = 100;

	// The Take of the thief's list: the thing changes hands once.
	const auto carries = [](const TacticalActor& who, UINT16 item) {
		int count = 0;
		for (std::size_t slot = 0; slot < who.inventory().size(); ++slot)
			if (who.inventory()[slot].exists() && who.inventory()[slot].usItem == item) count += who.inventory()[slot].ubNumberOfObjects;
		return count;
	};
	quiet(Middle() + 1, Middle() + 20);
	Put(guard.inventory()[BIGPOCK1POS], KnifeItem);
	Put(guard.inventory()[BIGPOCK2POS], CoinItem);
	const int knives = carries(ivan, KnifeItem);
	rob();
	number = first.questions.steals.empty() ? 0 : first.questions.steals[0].number;
	CHECK(number && take(one, {ivanId, number, {BIGPOCK1POS}}) == CoopBookOutcome::Applied, "the thief takes the knife");
	CHECK(carries(ivan, KnifeItem) == knives + 1 && !carries(guard, KnifeItem) && carries(guard, CoinItem) == 1, "one knife, in one pair of hands");
	CHECK(take(one, {ivanId, number, {BIGPOCK1POS}}) == CoopBookOutcome::Stale && carries(ivan, KnifeItem) == knives + 1, "the list was answered");

	// A tap in the wall of the sector: what the page says, what it costs and what it does.
	const INT32 tapTile = Middle() - 4;
	static DB_STRUCTURE tapKind{};
	static DB_STRUCTURE_REF tapRef{};
	static STRUCTURE tap{};
	static LEVELNODE tapNode{};
	const TILE_ELEMENT keptTile = gTileDatabase[0];
	const INT32 keptTiles = giNumberOfTiles;
	gTileDatabase[0].fType = FIRSTDECORATIONS;
	giNumberOfTiles = 1;
	std::strcpy(gTilesets[giCurrentTilesetID].TileSurfaceFilenames[FIRSTDECORATIONS], "tap.sti");
	tapKind.usStructureNumber = 3;
	tapRef.pDBStructure = &tapKind;
	tap.pDBStructureRef = &tapRef;
	tap.fFlags = STRUCTURE_GENERIC | STRUCTURE_BASE_TILE | STRUCTURE_OBSTACLE;
	tap.sGridNo = tapTile;
	tapNode.pStructureData = &tap;
	GetMapElement(tapTile).pStructureHead = &tap;
	GetMapElement(tapTile).pStructHead = &tapNode;
	std::memset(gubWorldMovementCosts[tapTile], TRAVELCOST_OBSTACLE, MAXDIR * 2);
	std::strcpy(gInteractiveStructure[0].szTileSetName, "tap.sti");
	gInteractiveStructure[0].tileindexvector = {3};
	gInteractiveStructure[0].sActionType = INTERACTIVE_STRUCTURE_WATERTAP;
	gMaxInteractiveStructureRead = 1;
	quiet(Middle() + 9, Middle() + 20);
	for (int look = 0; look < 100000 && first.places.places.empty(); ++look) first.write(one);
	CHECK(first.places.places.size() == 1 && first.places.places[0].tile == tapTile &&
		first.places.places[0].action == INTERACTIVE_STRUCTURE_WATERTAP, "the player's cursor learns of the tap");
	CHECK(PriceDedicatedCoopWorldUse(ivan, CoopPointerAsk::Place, tapTile, from, cost) && PythSpacesAway(from, tapTile) == 1 && cost > 20,
		"the way to it and the drink");
	CHECK(place({ivanId, tapTile, 0, false}).outcome == CoopBookOutcome::Applied && ivan.pendingAction().action() == MERC_INTERACTIVEACTION &&
		ivan.pendingAction().secondaryData() == tapTile && ivan.pendingAction().tertiaryData() == INTERACTIVE_STRUCTURE_WATERTAP,
		"the merc walks up to it");
	quiet(Middle() + 9, Middle() + 20);
	stands(ivan, bodies[0], tapTile + 1);
	const INT16 before = ivan.actionPoints().current();
	CHECK(place({ivanId, tapTile, 0, false}).outcome == CoopBookOutcome::Applied && ivan.actionPoints().current() == before - 20,
		"and drinks from beside it, for stock's points");
	CHECK(unlocked(), "nothing here locks the server");
	quiet(Middle() + 1, Middle() + 20);
	OfferDedicatedCoopParley(ivan, guard);
	first.write(one);
	CHECK(first.questions.parleys.size() == 1, "a question stands open as the squad leaves");
	gMaxInteractiveStructureRead = 0;
	gTilesets[giCurrentTilesetID].TileSurfaceFilenames[FIRSTDECORATIONS][0] = 0;
	gTileDatabase[0] = keptTile;
	giNumberOfTiles = keptTiles;
	GetMapElement(tapTile).pStructureHead = nullptr;
	GetMapElement(tapTile).pStructHead = nullptr;
	for (TacticalActor* actor : {&ivan, &fox, &guard})
	{
		GetMapElement(actor->position().gridNo()).pStructureHead = nullptr;
		actor->animationCache().reset();
	}
	for (int index = 0; index < NUMANIMATIONSURFACETYPES; ++index) gAnimSurfaceDatabase[index] = kept[index];

	// Another sector: what was open belongs to the old one.
	NotifyJa2TacticalWorldLoaded(2);
	one.worldGeneration = CaptureJa2TacticalWorld().worldGeneration;
	first.write(one);
	CHECK(first.questions.parleys.empty() && first.questions.steals.empty(), "the old questions are gone");

	lines.stop();
	InstallDedicatedServerOptions(DedicatedServerOptions{});
	MemFree(gubWorldMovementCosts);
	gubWorldMovementCosts = nullptr;
	ShutDownPathAI();
	ReleaseWorldTileMap();
	if (failures) return 1;
	std::puts("native coop world use tests passed");
	return 0;
}
