// Stock's autoresolve on a co-op server: the army meets two mercs of two players (or the
// militia), and the battle is fought by the real autoresolve code, step by step, through
// the orders and pages of the shared book. No battle rule is replaced; the enemies are
// only made easy to hit. Creatures who attack the sector come without a group, and are met
// in the same panel and the same window. Each case runs in its own process.
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopAutoResolve.h"
#include "DedicatedCoopBook.h"
#include "DedicatedCoopPlayers.h"
#include "DedicatedServerOptions.h"
#include "Auto Resolve Coop.h"
#include "Auto Resolve Internal.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "GameInitOptionsScreen.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "Game Clock.h"
#include "Strategic Movement.h"
#include "StrategicGroupHost.h"
#include "Campaign Types.h"
#include "strategicmap.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "Queen Command.h"
#include "Creature Spreading.h"
#include "strategic.h"
#include "Strategic AI.h"
#include "Animation Data.h"
#include "PreBattle Interface.h"
#include "Assignments.h"
#include "Squads.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Soldier Profile.h"
#include "Overhead.h"
#include "screenids.h"
#include "gameloop.h"
#include "World Tile Map.h"
#include "worlddef.h"
#include "MemMan.h"
#include "Music Control.h"
#include "Quests.h"
#include "FileMan.h"
#include "random.h"
#include <Engine/Core/SimulationRandom.h>
#include <Multiplayer/CoopAutoResolve.h>
#include <Multiplayer/CoopCampaignSections.h>
#include <Multiplayer/CoopLaptopOrders.h>
#include <Multiplayer/CoopOptions.h>
#include <Multiplayer/CoopPlacement.h>
#include <Multiplayer/CoopPlayers.h>
#include <Multiplayer/CoopSaves.h>
#include <vfs/Core/vfs_init.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }
extern BOOLEAN fInMapMode;
void SetupSurrenderInterface(); // Auto Resolve.cpp

using namespace CoopSession;

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
constexpr UINT32 Minute = 1875;
constexpr std::uint64_t Epoch = 5;
using Order = CoopAutoResolveOrder;
using Status = CoopAutoResolveStatus;

PeerIdentity Player(std::uint8_t number)
{
	PeerIdentity player{};
	player[0] = number;
	return player;
}
const PeerIdentity Ann = Player(1), Bob = Player(2);

TacticalActor& Merc(unsigned slot, INT8 health)
{
	auto& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{static_cast<UINT16>(slot)}; actor.identity().incarnation() = 101 + slot;
	actor.identity().profile() = static_cast<UINT8>(21 + slot); actor.identity().bodyType() = REGMALE;
	actor.roster().active() = TRUE; actor.roster().team() = OUR_TEAM; actor.roster().inSector() = FALSE;
	actor.deployment().setSector(9, 1, 0); actor.deployment().groupId() = 0;
	actor.deployment().previousSectorId() = SECTOR(8, 1);
	actor.vitals().health() = health; actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.statistics().experienceLevel() = 6; actor.statistics().leadership() = 20;
	actor.statistics().strength() = actor.statistics().agility() = actor.statistics().dexterity() = 95;
	actor.statistics().marksmanship() = 95;
	actor.assignment().current() = actor.assignment().previous() = NO_ASSIGNMENT;
	auto& profile = gMercProfiles[actor.identity().profile()];
	profile.bLife = health; profile.bLifeMax = 100; profile.ubFaceIndex = static_cast<UINT8>(40 + slot); profile.usVoiceIndex = 200 + slot;
	profile.bExpLevel = 6; profile.bLeadership = 20; profile.bWisdom = 80; // what they learn is counted from here
	profile.bStrength = profile.bAgility = profile.bDexterity = profile.bMarksmanship = 95;
	const std::wstring name = L"Merc" + std::to_wstring(slot);
	std::copy_n(name.c_str(), name.size() + 1, actor.identity().name());
	CHECK(AdoptJa2TacticalEntity(actor), "merc adopted");
	CHECK(AddCharacterToSquad(&actor, static_cast<INT8>(FIRST_SQUAD + slot)), "merc joins a real squad");
	return actor;
}

// The server around it: two players with a book each, who lead one merc each.
struct Table
{
	std::uint64_t now = 1000;
	std::vector<PeerIdentity> here{Ann, Bob};
	std::uint64_t militia = 0;
	bool mayBegin = true;
	const char* failure = nullptr;
	CoopBookPublisher books[2];
	std::unique_ptr<CoopBookStore> pages[2] = {std::make_unique<CoopBookStore>(), std::make_unique<CoopBookStore>()};

	static CoopBookView View(int player)
	{
		CoopBookView view;
		view.player = player ? Bob : Ann;
		view.strategic = true;
		view.timeLeader = player == 0;
		return view;
	}
	bool frame(std::uint64_t passed = 100)
	{
		now += passed;
		DedicatedCoopAutoResolveFrame frame;
		frame.nowMilliseconds = now; frame.players = here; frame.militiaBattle = militia; frame.mayBegin = mayBegin;
		frame.leaders = [](const std::vector<TacticalEntityId>& mercs) {
			std::vector<PeerIdentity> out;
			for (const auto& merc : mercs) out.push_back(merc.slot ? Bob : Ann);
			return out;
		};
		return UpdateDedicatedCoopAutoResolve(frame, failure);
	}
	void publish()
	{
		TransportPeer transport;
		for (int player : {0, 1})
		{
			WriteDedicatedCoopAutoResolve(View(player), books[player]);
			books[player].flush(transport, Epoch, [&](const std::uint8_t* bytes, std::size_t size) {
				return pages[player]->receive(bytes, size, Epoch);
			});
		}
	}
	bool fight(int player, CoopAutoResolveFight& out)
	{
		publish();
		const auto* page = pages[player]->page(CoopBookChapter::AutoResolve, CoopAutoResolveFightPage);
		if (!page) return false;
		CoopBookReader from(page->bytes);
		return ReadCoopAutoResolveFight(from, out);
	}
	bool state(int player, CoopAutoResolveState& out)
	{
		publish();
		const auto* page = pages[player]->page(CoopBookChapter::AutoResolve, CoopAutoResolveStatePage);
		if (!page) return false;
		CoopBookReader from(page->bytes);
		return ReadCoopAutoResolveState(from, out);
	}
	CoopBookAnswer order(int player, Order wanted, std::uint64_t fight, const TacticalEntityId& merc = {}, bool yes = false)
	{
		CoopAutoResolveRequest request;
		request.fight = fight; request.yes = yes; request.slot = merc.slot; request.incarnation = merc.incarnation;
		CoopBookWriter bytes;
		WriteCoopAutoResolveRequest(bytes, wanted, request);
		CoopBookOrder order;
		order.sessionEpoch = Epoch; order.number = 1; order.kind = CoopAutoResolveOrderKind(wanted); order.bytes = bytes.bytes();
		return OrderDedicatedCoopAutoResolve(View(player), order);
	}
	// Until the battle is over. The players refuse to lay down their arms.
	bool fightOn(std::uint64_t id)
	{
		for (int step = 0; step < 20000; ++step)
		{
			if (!frame(200)) return false;
			if (gpAR->ubBattleStatus != BATTLE_IN_PROGRESS) return true;
			if (gpAR->fPendingSurrender)
				for (int player : {0, 1}) (void)order(player, Order::Surrender, id);
		}
		return false;
	}
};

using Outcome = CoopBookOutcome;

void Calm()
{
	for (INT32 i = 0; i < gpAR->ubEnemies; ++i) gpEnemies[i].usAttack = 0;
	for (INT32 i = 0; i < gpAR->ubMercs; ++i) gpMercs[i].usAttack = 0;
}

// The enemies fall at the first hit, and neither side is lucky: who wins is no question.
void Uneven()
{
	for (INT32 i = 0; i < gpAR->ubEnemies; ++i)
	{
		gpEnemies[i].pSoldier->vitals().health() = OKLIFE;
		gpEnemies[i].usAttack = 1;
	}
	for (INT32 i = 0; i < gpAR->ubMercs; ++i)
		if (gpMercs[i].pSoldier->vitals().health() >= OKLIFE) gpMercs[i].usAttack = 1000;
	for (INT32 i = 0; i < gpAR->ubCivs; ++i) gpCivs[i].usAttack = 1000;
}

// What goes on while a battle's own window holds the campaign.
void BesideTheWindow()
{
	const std::uint16_t fast = CoopAutoResolveOrderKind(Order::Fast), done = CoopPlacementOrderKind(CoopPlacementOrder::Done);
	CHECK(DedicatedCoopOrderGoesWith(CoopBookChapter::AutoResolve, fast) && !DedicatedCoopOrderGoesWith(CoopBookChapter::AutoResolve, done) &&
		DedicatedCoopOrderGoesWith(CoopBookChapter::Placement, done) && !DedicatedCoopOrderGoesWith(CoopBookChapter::Placement, fast),
		"each window takes its own buttons");
	for (const auto window : {CoopBookChapter::AutoResolve, CoopBookChapter::Placement})
	{
		CHECK(DedicatedCoopOrderGoesWith(window, CoopChatSayOrder) && DedicatedCoopOrderGoesWith(window, CoopSharedOptionOrder), "the players talk");
		CHECK(DedicatedCoopOrderGoesWith(window, CoopPlayerNameOrder), "whoever comes back says their name, which their game sends once");
		CHECK(DedicatedCoopOrderGoesWith(window, CoopCampaignHaveOrder), "and what they still have of the campaign");
		CHECK(DedicatedCoopOrderGoesWith(window, CoopLoadAnswerOrder), "a question that was open before can still be answered");
		CHECK(DedicatedCoopOrderGoesWith(window, CoopLaptopOrderKind(CoopLaptopOrder::Mail)) &&
			DedicatedCoopOrderGoesWith(window, CoopLaptopOrderKind(CoopLaptopOrder::ReadFile)) &&
			DedicatedCoopOrderGoesWith(window, CoopLaptopOrderKind(CoopLaptopOrder::Seen)) &&
			!DedicatedCoopOrderGoesWith(window, CoopLaptopOrderKind(CoopLaptopOrder::HireAim)) &&
			!DedicatedCoopOrderGoesWith(window, CoopLaptopOrderKind(CoopLaptopOrder::BuyIntel)), "a laptop that closed keeps what was read, and buys nothing");
		CHECK(!DedicatedCoopOrderGoesWith(window, CoopSaveOrder) && !DedicatedCoopOrderGoesWith(window, CoopLoadOrder) &&
			!DedicatedCoopOrderGoesWith(window, CoopBookOrderKind(CoopBookChapter::Assignments, 0)) && !DedicatedCoopOrderGoesWith(window, 0),
			"and the campaign waits");
	}
}

// Two players: who may press what, and what each of them sees.
void Mercs(DedicatedCoopArrivalState& state, std::uint64_t decision, TacticalActor& ann, TacticalActor& bob, UINT8 army)
{
	Table table;
	const auto annId = GetJa2TacticalEntityId(ann), bobId = GetJa2TacticalEntityId(bob);
	CHECK(table.order(0, Order::Start, decision + 1).outcome == Outcome::Stale && !DedicatedCoopAutoResolveActive(), "only the battle that waits can be started");
	CHECK(table.order(0, Order::Pause, decision).outcome == Outcome::Stale, "nothing to press before it begins");
	CHECK(table.order(1, Order::Start, decision).outcome == Outcome::Applied && DedicatedCoopAutoResolveActive() && gpAR, "either player starts it");
	if (!gpAR) return;
	CHECK(table.order(0, Order::Start, decision).outcome == Outcome::Applied, "the other player's click a moment later is no mistake");
	CHECK(state.front() && state.front()->id == decision && !state.failure(), "the decision holds the campaign while they fight");
	CHECK(table.frame(), "a first frame");
	CoopAutoResolveFight one, two;
	CoopAutoResolveState now;
	CHECK(table.fight(0, one) && table.fight(1, two) && table.state(0, now) && CoopAutoResolveStateFits(one, now), "both players get the window");
	CHECK(one.fight == decision && one.x == 9 && one.y == 1 && one.mercs.size() == 2 && one.enemyCount == 3 && one.enemies.size() == 3 && !one.militiaCount,
		"two mercs against three soldiers");
	if (one.mercs.size() != 2 || two.mercs.size() != 2) return;
	const std::size_t annAt = one.mercs[0].slot == annId.slot ? 0 : 1, bobAt = 1 - annAt;
	CHECK(one.mercs[annAt].mine && !one.mercs[bobAt].mine && !two.mercs[annAt].mine && two.mercs[bobAt].mine, "each player's own merc is theirs");
	CHECK(one.mercs[annAt].face == 40 && one.mercs[annAt].voice == 200 && one.mercs[annAt].name == L"Merc0", "with a face, a voice and a name");
	CHECK(one.retreat && two.retreat && one.enemies[0].cell == CoopAutoResolveKind::Troop && one.enemies[0].soldier == CoopAutoResolveKind::Troop, "there is a way back");
	CHECK(now.status == Status::Fighting && !now.paused && now.aliveMercs == 2 && now.aliveEnemies == 3 && now.mercs[0].cell.life == 100, "everybody stands");

	CHECK(table.order(0, Order::Pause, decision).outcome == Outcome::Applied && gpAR->fPaused, "pause");
	const auto elapsed = gpAR->uiTotalElapsedBattleTimeInMilliseconds;
	for (int i = 0; i < 100; ++i) CHECK(table.frame(200), "a frame");
	CHECK(gpAR->uiTotalElapsedBattleTimeInMilliseconds == elapsed, "a paused battle stands still");
	CHECK(table.order(0, Order::Done, decision).outcome == Outcome::Stale && table.order(0, Order::Bandage, decision).outcome == Outcome::Stale &&
		table.order(0, Order::Surrender, decision, {}, true).outcome == Outcome::Stale, "the buttons that are not there do nothing");

	// Nobody commands the other player's merc.
	auto answer = table.order(1, Order::RetreatMerc, decision, annId);
	CHECK(answer.outcome == Outcome::Refused && !DedicatedCoopPlayerName(Ann).empty() &&
		answer.text.find(DedicatedCoopPlayerName(Ann)) != std::wstring::npos, "the other player's merc stays, and the player is told whose it is");
	CHECK(table.order(1, Order::RetreatMerc, decision, {bobId.slot, bobId.incarnation + 1}).outcome == Outcome::Stale, "nobody who is not there");
	CHECK(table.order(1, Order::RetreatAll, decision).outcome == Outcome::Applied, "retreat");
	CHECK(table.state(0, now) && now.mercs[bobAt].cell.flags == CoopAutoResolveCell::Retreating && !now.mercs[annAt].cell.flags,
		"calls back the player's own mercs only");

	// Nobody sees it: it waits.
	CHECK(table.order(1, Order::Fast, decision).outcome == Outcome::Applied && !gpAR->fPaused, "the other player may set the speed");
	table.here.clear();
	for (int i = 0; i < 100; ++i) CHECK(table.frame(200), "a frame");
	CHECK(gpAR->uiTotalElapsedBattleTimeInMilliseconds == elapsed, "the battle waits for a player who can see it");
	table.here = {Ann, Bob};

	// Nobody shoots until Bob's merc is away.
	Calm();
	for (int i = 0; i < 1000 && !(gpMercs[bobAt].uiFlags & CELL_RETREATED); ++i) CHECK(table.frame(200), "a frame");
	CHECK(table.state(0, now) && now.status == Status::Fighting && now.mercs[bobAt].cell.flags & CoopAutoResolveCell::Retreated &&
		!(now.mercs[annAt].cell.flags & (CoopAutoResolveCell::Retreating | CoopAutoResolveCell::Retreated)), "one gets away, the other fights on");
	CHECK(table.order(1, Order::RetreatMerc, decision, bobId).outcome == Outcome::Refused, "nobody leaves twice");

	Uneven();
	CHECK(table.fightOn(decision), "the battle comes to an end");
	if (failures) return;
	CHECK(table.state(0, now) && now.status == Status::Victory && now.aliveMercs == 2 && !now.aliveEnemies && now.elapsedMilliseconds,
		"the merc who stayed wins it, and stock counts the living");
	CHECK(now.bandage != CoopAutoResolveBandage::None, "and the bandage button says whether it works");
	const auto* sounds = table.pages[0]->page(CoopBookChapter::AutoResolve, CoopAutoResolveSoundPage);
	CHECK(sounds, "a battle makes noise");
	if (sounds)
	{
		CoopBookReader from(sounds->bytes);
		CoopAutoResolveSounds heard;
		CHECK(ReadCoopAutoResolveSounds(from, heard) && heard.newest && !heard.sounds.empty(), "which the players hear");
	}
	CHECK(table.order(0, Order::Pause, decision).outcome == Outcome::Stale && table.order(0, Order::RetreatAll, decision).outcome == Outcome::Stale, "it is over");
	CHECK(state.size() == 1, "and waits for the Done button");
	CHECK(table.order(1, Order::Done, decision).outcome == Outcome::Applied && table.frame() && !table.failure, "which either player presses");
	CHECK(!DedicatedCoopAutoResolveActive() && !gpAR && !IsPacedBattleActive() && !state.size() && !state.failure() && !IsHeadlessPreBattleActive(),
		"the campaign goes on");
	CHECK(!GetGroup(army) && !NumNonPlayerTeamMembersInSector(9, 1, ENEMY_TEAM), "the army is gone from the map");
	// Stock sends nobody away from a battle that was won, but it is no victory for who ran.
	const auto& won = gMercProfiles[ann.identity().profile()].records;
	const auto& ran = gMercProfiles[bob.identity().profile()].records;
	CHECK(ann.vitals().health() > 0 && !ann.deployment().isBetweenSectors() && bob.vitals().health() > 0 && !bob.deployment().isBetweenSectors(),
		"both hold the sector");
	CHECK(won.usBattlesAutoresolve == 1 && !won.usBattlesRetreated && !ran.usBattlesAutoresolve && ran.usBattlesRetreated == 1,
		"and their records tell who fought it");
	CHECK(!table.fight(0, one) && !table.fight(1, two), "and the window closes");
}

// Both players call their mercs back: nobody of ours is left in the sector.
void EverybodyLeaves(DedicatedCoopArrivalState& state, std::uint64_t decision, TacticalActor& ann, TacticalActor& bob, UINT8 army)
{
	Table table;
	CHECK(table.order(0, Order::Start, decision).outcome == Outcome::Applied && table.frame() && gpAR, "it begins");
	if (!gpAR) return;
	CHECK(GetMusicMode() == MUSIC_TACTICAL_ENEMYPRESENT, "to the song of the enemy");
	for (int player : {0, 1}) CHECK(table.order(player, Order::RetreatAll, decision).outcome == Outcome::Applied, "both call their mercs back");
	Calm();
	CHECK(table.fightOn(decision), "until nobody is left");
	CoopAutoResolveState now;
	CHECK(table.state(0, now) && now.status == Status::Retreat && now.bandage == CoopAutoResolveBandage::None && now.aliveMercs == 2 && now.aliveEnemies == 3,
		"which is no defeat");
	CHECK(table.order(0, Order::Done, decision).outcome == Outcome::Applied && table.frame() && !table.failure && !DedicatedCoopAutoResolveActive() && !state.size(),
		"the campaign goes on");
	CHECK(ann.deployment().isBetweenSectors() && bob.deployment().isBetweenSectors(), "with both on their way out");
	CHECK(GetGroup(army) && NumNonPlayerTeamMembersInSector(9, 1, ENEMY_TEAM) == 3 && StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled,
		"and the army in the sector");
	for (const TacticalActor* merc : {&ann, &bob})
	{
		const auto& records = gMercProfiles[merc->identity().profile()].records;
		CHECK(records.usBattlesRetreated == 1 && !records.usBattlesAutoresolve, "their records tell that they ran");
	}
}

// Stock's prison, and the script that begins its quest.
// More soldiers than stock's battle has cells for: who gets none stays out of it, and nobody is lost.
void Crowd(DedicatedCoopArrivalState& state, std::uint64_t decision)
{
	Table table;
	CHECK(table.order(0, Order::Start, decision).outcome == Outcome::Applied && table.frame() && gpAR, "it begins");
	if (!gpAR) return;
	CHECK(gpAR->ubEnemies == 255 && gpAR->ubElites == 40 && gpAR->ubTroops == 215, "the best soldiers take the cells there are");
	unsigned stand = 0;
	for (INT32 i = 0; i < gpAR->ubEnemies; ++i) stand += gpEnemies[i].pSoldier && gpEnemies[i].pSoldier->vitals().health() ? 1 : 0;
	CHECK(stand == 255, "with a soldier in each of them");
	CoopAutoResolveFight fight;
	CHECK(table.fight(0, fight) && fight.enemyCount == 255 && fight.enemies.size() == MaximumCoopAutoResolveEnemies, "the players see as many as stock draws");
	for (int player : {0, 1}) CHECK(table.order(player, Order::RetreatAll, decision).outcome == Outcome::Applied, "both call their mercs back");
	Calm();
	CHECK(table.fightOn(decision), "until nobody is left");
	CHECK(table.order(0, Order::Done, decision).outcome == Outcome::Applied && table.frame() && !table.failure && !DedicatedCoopAutoResolveActive() && !state.size(),
		"the campaign goes on");
	CHECK(NumNonPlayerTeamMembersInSector(9, 1, ENEMY_TEAM) == 273, "and every soldier is still in the sector");
}

bool InPrison(const TacticalActor& merc)
{
	return merc.assignment().current() == ASSIGNMENT_POW && merc.deployment().sectorX() == 13 && merc.deployment().sectorY() == 9 &&
		merc.vitals().health() > 0 && !merc.deployment().groupId();
}

// The enemy offers to take prisoners: every player answers for their own mercs.
void Offer(DedicatedCoopArrivalState& state, std::uint64_t decision, TacticalActor& ann, TacticalActor& bob, bool both)
{
	Table table;
	const auto annId = GetJa2TacticalEntityId(ann);
	CHECK(table.order(0, Order::Start, decision).outcome == Outcome::Applied && table.frame() && gpAR, "it begins");
	if (!gpAR) return;
	Calm();
	SetupSurrenderInterface(); // stock rolls for it, and seldom
	CHECK(table.frame() && gpAR->fPendingSurrender, "the enemy waits for an answer");
	CoopAutoResolveState one, two;
	CHECK(table.state(0, one) && table.state(1, two) && one.surrenderOffered && one.surrenderAsked && two.surrenderOffered && two.surrenderAsked,
		"which both players have to give");
	CHECK(table.order(0, Order::Fast, decision).outcome == Outcome::NotNow && table.order(1, Order::RetreatAll, decision).outcome == Outcome::NotNow,
		"before anything else");
	CHECK(table.order(0, Order::Surrender, decision, {}, true).outcome == Outcome::Applied && table.frame(), "one gives up");
	CHECK(table.state(0, one) && table.state(1, two) && one.surrenderOffered && !one.surrenderAsked && two.surrenderAsked && gpAR->fPendingSurrender,
		"and the other is still asked");
	CHECK(table.order(0, Order::Surrender, decision, {}, false).outcome == Outcome::Stale, "an answer stands");
	if (both)
	{
		CHECK(table.order(1, Order::Surrender, decision, {}, true).outcome == Outcome::Applied, "so does the other");
		CHECK(table.fightOn(decision) && table.state(1, two) && two.status == Status::Surrendered, "then it is over");
	}
	else
	{
		CHECK(table.frame(60000) && gpAR->fPendingSurrender, "a minute is not too long");
		CHECK(table.frame(61000) && !gpAR->fPendingSurrender, "who says nothing fights on");
		CHECK(table.state(0, one) && one.status == Status::Fighting && !one.surrenderOffered, "alone");
		const std::size_t annAt = gpMercs[0].pSoldier == &ann ? 0 : 1;
		CHECK(one.mercs[annAt].cell.flags & CoopAutoResolveCell::LaidDownArms && !(one.mercs[1 - annAt].cell.flags & CoopAutoResolveCell::LaidDownArms),
			"without the merc who gave up");
		CHECK(table.order(0, Order::RetreatMerc, decision, annId).outcome == Outcome::Refused, "who does not get away any more");
		CHECK(table.order(1, Order::RetreatAll, decision).outcome == Outcome::Applied && table.fightOn(decision) && table.state(1, two) &&
			two.status == Status::Retreat, "the other one does");
	}
	CHECK(table.order(1, Order::Done, decision).outcome == Outcome::Applied && table.frame() && !table.failure && !DedicatedCoopAutoResolveActive() && !state.size(),
		"the campaign goes on");
	CHECK(InPrison(ann) && (both ? InPrison(bob) : bob.deployment().isBetweenSectors() && bob.assignment().current() != ASSIGNMENT_POW),
		"with those who gave up in prison, and nobody else");
	CHECK(gubQuest[QUEST_HELD_IN_ALMA] == QUESTINPROGRESS && gStrategicStatus.ubNumCapturedForRescue == (both ? 2 : 1), "from where they can be freed");
}

// Nobody of the players can fight: the militia do, and the window opens by itself.
void Militia(DedicatedCoopArrivalState& state, std::uint64_t decision, UINT8 army)
{
	Table table;
	table.militia = decision;
	table.here.clear();
	CHECK(table.frame() && !DedicatedCoopAutoResolveActive(), "no window without a player");
	table.here = {Bob};
	table.mayBegin = false;
	CHECK(table.frame() && !DedicatedCoopAutoResolveActive(), "nor while something else comes first");
	table.mayBegin = true;
	CHECK(table.frame() && DedicatedCoopAutoResolveActive() && gpAR, "it opens for one player");
	if (!gpAR) return;
	table.here = {Ann, Bob};
	CoopAutoResolveFight fight;
	CHECK(table.fight(0, fight) && fight.militiaCount == 9 && fight.militia.size() == 9 && fight.enemyCount == 3, "nine militia against three soldiers");
	CHECK(fight.militia[0].cell == CoopAutoResolveKind::Militia, "with their own faces");
	Uneven();
	CHECK(table.order(0, Order::Finish, decision).outcome == Outcome::Applied, "finish");
	CHECK(table.fightOn(decision), "the battle comes to an end");
	CoopAutoResolveState now;
	CHECK(table.state(1, now) && now.status == Status::Victory && now.aliveMilitia, "the militia hold the sector");
	CHECK(table.order(0, Order::Done, decision).outcome == Outcome::Applied && table.frame() && !table.failure && !DedicatedCoopAutoResolveActive() && !state.size(),
		"the campaign goes on");
	CHECK(!GetGroup(army), "without the army");
}

// Stock has chosen the sector and the number, and would open its screens now.
void CreaturesCome(UINT8 code)
{
	ResetCreatureAttackVariables();
	guCreatureAttackType = CREATURE_ATTACK_TYPE_CREATURE;
	gubNumCreaturesAttackingTown = 3; gubSectorIDOfCreatureAttack = SECTOR(9, 1); gubCreatureBattleCode = code;
	gsCreatureInsertionCode = INSERTION_CODE_WEST; gsCreatureInsertionGridNo = 12345;
}
bool NoCreaturesLeft() { return !gubNumCreaturesAttackingTown && !gubCreatureBattleCode && !CreaturesAreAttacking(9, 1); }

// The server stops while the players still think, and another process goes on.
void StopAndResume(DedicatedCoopArrivalState& state, bool withoutGroup)
{
	std::optional<DedicatedCoopArrivalSaveState> saved;
	std::vector<std::uint8_t> bytes, again;
	DedicatedCoopArrivalSaveState loaded;
	CHECK(DedicatedCoopArrivalsSavable() && CaptureDedicatedCoopArrivals(saved) && saved && saved->creatures.number == 3 &&
		(saved->decisions[0].group == 0) == withoutGroup && EncodeDedicatedCoopArrivalSaveState(*saved, bytes) &&
		DecodeDedicatedCoopArrivalSaveState(bytes, loaded) && EncodeDedicatedCoopArrivalSaveState(loaded, again) && again == bytes,
		"the attack survives its own bytes");
	if (failures) return;
	auto damaged = bytes;
	damaged.resize(bytes.size() - 12); damaged[0] = 1;
	DedicatedCoopArrivalSaveState other;
	CHECK(DecodeDedicatedCoopArrivalSaveState(damaged, other) != withoutGroup, "nobody is asked about nobody, and an older save keeps its form");
	damaged = bytes; damaged[bytes.size() - 10] ^= 1;
	CHECK(!DecodeDedicatedCoopArrivalSaveState(damaged, other), "nor about creatures who attack somewhere else");
	const auto persistent = gfPersistantPBI; const auto code = GetEnemyEncounterCode();
	const auto x = gubPBSectorX, y = gubPBSectorY, z = gubPBSectorZ;
	UnbindDedicatedCoopArrivalState(state); state.reset();
	ResetCreatureAttackVariables(); guCreatureAttackType = CREATURE_ATTACK_TYPE_BANDIT; SetEnemyEncounterCode(NO_ENCOUNTER_CODE);
	gfPersistantPBI = persistent; gubPBSectorX = x; gubPBSectorY = y; gubPBSectorZ = z;
	StageDedicatedCoopArrivals(std::move(loaded));
	CHECK(BindDedicatedCoopArrivalState(state) && !state.failure() && state.size() == 1 && state.front() && state.front()->withoutGroup() == withoutGroup &&
		CreaturesAreAttacking(9, 1) && gubNumCreaturesAttackingTown == 3 && guCreatureAttackType == CREATURE_ATTACK_TYPE_CREATURE &&
		gsCreatureInsertionCode == INSERTION_CODE_WEST && gsCreatureInsertionGridNo == 12345 && GetEnemyEncounterCode() == code,
		"the next server knows them all");
}

bool AreCreatures(const CoopAutoResolveFight& fight)
{
	return std::all_of(fight.enemies.begin(), fight.enemies.end(), [](const CoopAutoResolveOther& other) {
		return other.cell == CoopAutoResolveKind::YoungMale || other.cell == CoopAutoResolveKind::YoungFemale ||
			other.cell == CoopAutoResolveKind::AdultMale || other.cell == CoopAutoResolveKind::AdultFemale;
	});
}

// Creatures attack the sector two mercs are in: the players' panel, and stock's autoresolve if they want it.
int CreaturesMeetMercs(DedicatedCoopArrivalState& state, TacticalActor& ann)
{
	using Prepared = DedicatedCoopArrivalPrepareResult;
	GROUP* const own = GetGroup(ann.deployment().groupId());
	CreaturesCome(CREATURE_BATTLE_CODE_PREBATTLEINTERFACE);
	CHECK(FindNativePreBattleSquad(9, 1) && !FindNativePreBattleSquad(8, 1), "somebody there can speak for the battle");
	CHECK(DeferDedicatedCoopCreatureAttack() == DedicatedCoopCreatureAttackResult::Pending && state.size() == 1 && !state.failure() &&
		state.front()->kind == DedicatedCoopArrivalKind::Battle && !state.front()->withoutGroup(), "the players are asked");
	CHECK(DeferDedicatedCoopCreatureAttack() == DedicatedCoopCreatureAttackResult::Pending && state.size() == 1, "once");
	if (failures) return 1;
	StopAndResume(state, false);
	if (failures) return 1;
	auto decision = state.front()->id;
	NativePreBattlePreparation report;
	const auto prepared = PrepareDedicatedCoopArrivalBattle(decision, report);
	CHECK(prepared == Prepared::Prepared && report.involvedMercs == 2, "the panel opens for both");
	CHECK(report.encounterCode == CREATURE_ATTACK_CODE && !report.enemiesKnown && !report.enemies, "about creatures, and nobody knows how many");
	CHECK(report.actions.autoResolve && report.actions.enterSector && !report.actions.retreat && !report.actions.tacticalPlacement,
		"who can be met by themselves or in the sector, but not left");
	CHECK(own && ResolvePreBattleGroup() == FindNativePreBattleSquad(9, 1) && gubPBSectorX == 9 && gubPBSectorY == 1 && !gubPBSectorZ, "in the sector they attack");
	CHECK(PrepareDedicatedCoopArrivalBattle(decision, report) == Prepared::Prepared, "a second look changes nothing");
	StopAndResume(state, false);
	if (failures) return 1;
	decision = state.front()->id;
	Table table;
	CHECK(table.order(0, Order::Start, decision).outcome == Outcome::Applied && table.frame() && gpAR, "autoresolve begins");
	if (!gpAR) return 1;
	CoopAutoResolveFight fight;
	CHECK(table.fight(0, fight) && fight.encounterCode == CREATURE_ATTACK_CODE && fight.mercs.size() == 2 && fight.enemyCount == 3 &&
		fight.enemies.size() == 3 && AreCreatures(fight), "against three creatures");
	Uneven();
	CHECK(table.fightOn(decision), "the battle comes to an end");
	CoopAutoResolveState now;
	CHECK(table.state(1, now) && now.status == Status::Victory && now.aliveMercs == 2, "which the mercs win");
	CHECK(table.order(1, Order::Done, decision).outcome == Outcome::Applied && table.frame() && !table.failure && !DedicatedCoopAutoResolveActive() &&
		!state.size(), "the campaign goes on");
	CHECK(NoCreaturesLeft() && !StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled, "without the creatures, and the sector is ours");
	return failures ? 1 : 0;
}

// Nobody of the players can fight them: the militia do, before their eyes, or the creatures win.
int CreaturesMeetOthers(DedicatedCoopArrivalState& state, bool creaturesWin)
{
	CreaturesCome(CREATURE_BATTLE_CODE_AUTORESOLVE);
	CHECK(DeferDedicatedCoopCreatureAttack() == DedicatedCoopCreatureAttackResult::Pending && state.size() == 1 && !state.failure() &&
		state.front()->withoutGroup() && state.front()->x == 9 && state.front()->y == 1, "nobody is asked, and nobody arrived");
	CHECK(DeferDedicatedCoopCreatureAttack() == DedicatedCoopCreatureAttackResult::Pending && state.size() == 1, "once");
	CoopCampaignArrival shown;
	CHECK(state.captureObservation(shown) && !shown.decision, "no panel opens");
	if (failures) return 1;
	StopAndResume(state, true);
	if (failures) return 1;
	auto decision = state.front()->id;
	Table table;
	table.militia = decision;
	CHECK(table.frame() && DedicatedCoopAutoResolveActive() && gpAR, "the window opens by itself");
	if (!gpAR) return 1;
	CoopAutoResolveFight fight;
	CoopAutoResolveState now;
	CHECK(table.fight(0, fight) && fight.militiaCount == (creaturesWin ? 0 : 9) && fight.mercs.size() == 2 && fight.enemyCount == 3 && AreCreatures(fight),
		"three creatures against whoever is there");
	if (creaturesWin)
	{
		for (INT32 i = 0; i < gpAR->ubEnemies; ++i) gpEnemies[i].usAttack = 1000;
		CHECK(table.fightOn(decision) && table.state(0, now) && now.status == Status::Defeat && !now.aliveMercs, "two unconscious mercs stop nobody");
		CHECK(table.order(0, Order::Done, decision).outcome == Outcome::Applied && table.frame() && !table.failure && !DedicatedCoopAutoResolveActive() &&
			!state.size() && NoCreaturesLeft(), "the campaign goes on");
		CHECK(!StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled, "and creatures hold no sector");
		return failures ? 1 : 0;
	}
	Uneven();
	CHECK(table.fightOn(decision), "the battle comes to an end");
	CHECK(table.state(0, now) && now.status == Status::Victory && now.aliveMilitia, "the militia hold the town");
	CHECK(table.order(0, Order::Done, decision).outcome == Outcome::Applied && table.frame() && !table.failure && !DedicatedCoopAutoResolveActive() &&
		!state.size() && NoCreaturesLeft(), "the campaign goes on");
	if (failures) return 1;
	// They come again, and no player watches: the server settles it at once, whoever wins. Without the luck
	// the ini gives a real battle nobody here ever hits.
	gGameExternalOptions.iAutoResolveLuckFactor = 1.0f;
	CreaturesCome(CREATURE_BATTLE_CODE_AUTORESOLVE);
	CHECK(DeferDedicatedCoopCreatureAttack() == DedicatedCoopCreatureAttackResult::Pending && state.front() && state.front()->id > decision, "another attack");
	if (failures) return 1;
	decision = state.front()->id;
	DedicatedCoopMilitiaBattleOutcome outcome;
	CHECK(ResolveDedicatedCoopMilitiaBattle(decision, outcome) == DedicatedCoopMilitiaBattleResult::Resolved && outcome.x == 9 && outcome.y == 1 &&
		outcome.enemies == 3 && outcome.militia, "is fought to its end");
	ApplyHeadlessAutoResolveSectorLoss();
	CHECK(!state.size() && !state.failure() && !gpAR && NoCreaturesLeft() && !StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled,
		"and the sector is ours after it, too");
	return failures ? 1 : 0;
}

// What the server cannot offer leaves the attack to its caller, untouched.
void NoCreatureBattle(DedicatedCoopArrivalState& state)
{
	using Result = DedicatedCoopCreatureAttackResult;
	const auto code = GetEnemyEncounterCode();
	CHECK(DeferDedicatedCoopCreatureAttack() == Result::NoBattle && !state.size(), "no attack, no battle");
	CreaturesCome(CREATURE_BATTLE_CODE_TACTICALLYADD);
	CHECK(DeferDedicatedCoopCreatureAttack() == Result::NoBattle && !state.size(), "in the loaded sector they come as in stock");
	CreaturesCome(CREATURE_BATTLE_CODE_PREBATTLEINTERFACE);
	gubSectorIDOfCreatureAttack = SECTOR(8, 1);
	CHECK(DeferDedicatedCoopCreatureAttack() == Result::NoBattle && !state.size() && gubNumCreaturesAttackingTown == 3 && GetEnemyEncounterCode() == code &&
		!DedicatedCoopArrivalWaitsForMap(), "nobody of ours is in that sector");
	ResetCreatureAttackVariables();
}
}

int main(int argc, char** argv)
{
	using Prepared = DedicatedCoopArrivalPrepareResult;
	const auto wanted = [&](const char* name) { return argc == 2 && std::strcmp(argv[1], name) == 0; };
	const bool militia = wanted("--militia"), atOnce = wanted("--server-stops"), leave = wanted("--retreat"),
		captured = wanted("--surrender"), prisoner = wanted("--one-surrenders"), crowd = wanted("--crowd");
	const bool creatures = wanted("--creatures"), creaturesMilitia = wanted("--creatures-militia"), creaturesWin = wanted("--creatures-win");
	const bool attacked = creatures || creaturesMilitia || creaturesWin;
	if (argc > 2 || (argc == 2 && !militia && !atOnce && !leave && !captured && !prisoner && !crowd && !attacked)) return 2;
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	// As on a server: a failed assertion ends the step with its own words.
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	CHECK(InstallGameSimulationRandom(20261225) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "actual native fixture starts");
	CHECK(InitializeMemoryManager(), "native allocator starts");
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-coop-auto-resolve-fixture";
	profile->m_root = vfs::Path(NATIVE_COOP_TRAVEL_FIXTURE_ROOT); profile->m_writable = false;
	auto* location = new vfs_init::Location(); location->m_type = L"DIRECTORY";
	profile->addLocation(location, true); config.addProfile(profile, true);
	// The history and the corpses of an unloaded sector go to files.
	const auto root = std::filesystem::temp_directory_path() /
		("ja2-coop-auto-resolve-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	std::filesystem::create_directories(root / "TEMP");
	std::filesystem::create_directories(root / "scripts");
	{
		std::ofstream script(root / "scripts" / "Quests.lua");
		script << "function InternalStartQuest(q, x, y, history) SetQuest(q, 1) end\n";
		CHECK(script.good(), "the quest script is written");
	}
	if (attacked)
	{
		// Creatures come without a group, and stock takes such a sector twice: when the battle is won, and when
		// what is left of the enemy goes. The fixture's own script allows a second time only in A10.
		std::ofstream script(root / "scripts" / "strategicmap.lua");
		script << "function HandleSectorLiberation(x, y, z, firstTime) assert(x == 9 and y == 1 and z == 0) end\n";
		CHECK(script.good(), "the script of a sector that is taken is written");
	}
	auto* files = new vfs_init::Profile();
	files->m_name = L"native-coop-auto-resolve-files";
	files->m_root = vfs::Path(root.generic_u8string()); files->m_writable = true;
	auto* all = new vfs_init::Location(); all->m_type = L"DIRECTORY";
	files->addLocation(all, true); config.addProfile(files, true);
	CHECK(vfs_init::initVirtualFileSystem(config, false) && InitializeFileManager(nullptr), "test-owned Lua mounted without installed assets");
	CHECK(AllocateWorldTileMap(WORLD_MAX), "world storage without a sector");
	if (failures) return 1;
	GetJa2SoldierRepository().initializeSlots(); ResetJa2TacticalActorRosters();
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	fInMapMode = TRUE; gTacticalStatus.fDidGameJustStart = FALSE; gTacticalStatus.fEnemyInSector = FALSE;
	gbPlayerNum = OUR_TEAM; gfAtLeastOneMercWasHired = TRUE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	gTacticalStatus.Team[ENEMY_TEAM].bFirstID = SoldierID{20}; gTacticalStatus.Team[ENEMY_TEAM].bLastID = SoldierID{27};
	gTacticalStatus.Team[MILITIA_TEAM].bFirstID = SoldierID{40}; gTacticalStatus.Team[MILITIA_TEAM].bLastID = SoldierID{47};
	gGameOptions.fNewTraitSystem = FALSE; gGameExternalOptions.fDisease = FALSE; gGameOptions.ubSquadSize = 6;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 2; gGameExternalOptions.gfAllowReinforcements = FALSE;
	// What a hit is worth, and how much a merc learns from it: divisors the ini gives a real game.
	LoadGameAPBPConstants();
	gGameExternalOptions.iMeleeDamageModifier = 100; gGameExternalOptions.iAutoResolveLuckFactor = 0.0f;
	for (UINT16* points : {&gGameExternalOptions.usHealthSubpointsToImprove, &gGameExternalOptions.usStrengthSubpointsToImprove,
			&gGameExternalOptions.usDexteritySubpointsToImprove, &gGameExternalOptions.usAgilitySubpointsToImprove,
			&gGameExternalOptions.usWisdomSubpointsToImprove, &gGameExternalOptions.usMarksmanshipSubpointsToImprove,
			&gGameExternalOptions.usMedicalSubpointsToImprove, &gGameExternalOptions.usMechanicalSubpointsToImprove,
			&gGameExternalOptions.usExplosivesSubpointsToImprove, &gGameExternalOptions.usLeadershipSubpointsToImprove}) *points = 50;
	gGameExternalOptions.usLevelSubpointsToImprove = 350;
	gGameOptions.ubDifficultyLevel = DIF_LEVEL_EASY; zDiffSetting[DIF_LEVEL_EASY].iNumKillsPerProgressPoint = 10;
	gGameExternalOptions.iMaxEnemyGroupSize = 20; gGameExternalOptions.ubGameMaximumNumberOfEnemies = 32;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0); RestoreJa2CampaignClock(Minute * 60, Minute * 60);
	SetJa2TacticalWorldSector(0, 0, -1); SetPendingNewScreen(NO_PENDING_SCREEN); gusSelectedSoldier = NOBODY;
	SetSelectedDestChar(-1); UnLockPauseState(); PauseGame(); SetEnemyEncounterCode(NO_ENCOUNTER_CODE);
	for (auto& sector : SectorInfo)
	{
		sector.ubGarrisonID = NO_GARRISON;
		for (auto& terrain : sector.ubTraversability) terrain = GROUNDBARRIER;
	}
	SectorInfo[SECTOR(9, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = SectorInfo[SECTOR(9, 1)].ubTraversability[WEST_STRATEGIC_MOVE] = ROAD;
	SectorInfo[SECTOR(10, 1)].ubTraversability[WEST_STRATEGIC_MOVE] = SectorInfo[SECTOR(8, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = ROAD;
	// The morale of a merc counts how far the campaign is: that needs a site that matters, and land to walk on.
	NUMBER_OF_SAMS = 1; gpSamSectorX[0] = 2; gpSamSectorY[0] = 4;
	for (const auto sector : {SECTOR(2, 4), SECTOR(8, 1), SECTOR(9, 1), SECTOR(10, 1)})
		SectorInfo[sector].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].bNameId = BLANK_SECTOR;
	gModSettings.ubInitialPOWSectorX = 13; gModSettings.ubInitialPOWSectorY = 9;
	for (int place : {0, 1, 2})
	{
		gModSettings.iInitialPOWGridNo[place] = 1000 + place;
		gModSettings.iInitialPOWItemGridNo[place] = 2000 + place;
	}
	InitSquads();
	const INT8 health = militia || creaturesMilitia || creaturesWin ? 1 : 100;
	TacticalActor& ann = Merc(0, health);
	TacticalActor& bob = Merc(1, health);
	if (militia || creaturesMilitia) SectorInfo[SECTOR(9, 1)].ubNumberOfCivsAtLevel[REGULAR_MILITIA] = 9;
	if (attacked)
	{
		DedicatedCoopArrivalState state;
		CHECK(!failures && BindDedicatedCoopArrivalState(state), "the server keeps arrivals");
		if (!failures) NoCreatureBattle(state);
		if (!failures) (void)(creatures ? CreaturesMeetMercs(state, ann) : CreaturesMeetOthers(state, creaturesWin));
		CHECK(GetPendingNewScreen() != MSG_BOX_SCREEN && !PauseStateLocked() && !IsJa2TacticalWorldLoaded(), "no box waits, and no sector is open");
		if (failures) std::printf("the server says: %s\n", state.failure() ? state.failure() : "nothing");
		ResetDedicatedCoopAutoResolve();
		UnbindDedicatedCoopArrivalState(state);
		RemoveAllGroups(); GetJa2CampaignEventQueue().clear();
		std::error_code ignored; std::filesystem::remove_all(root, ignored);
		if (!failures) std::printf("co-op autoresolve (%s) passed\n", argv[1] + 2);
		return failures ? 1 : 0;
	}
	GROUP* const attacker = CreateNewEnemyGroupDepartingFromSector(SECTOR(10, 1), 0, 3, 0, 0, 0, 0);
	CHECK(attacker && attacker->ubGroupID, "the army has a real group");
	if (failures) return 1;
	attacker->ubSectorX = 9; attacker->ubPrevX = 10; attacker->ubPrevY = 1;
	const UINT8 army = attacker->ubGroupID;
	if (crowd) { SectorInfo[SECTOR(9, 1)].ubNumElites = 40; SectorInfo[SECTOR(9, 1)].ubNumTroops = 230; }
	GROUP* const own = GetGroup(ann.deployment().groupId());

	DedicatedCoopArrivalState state;
	CHECK(BindDedicatedCoopArrivalState(state) && DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, attacker, militia ? nullptr : own) &&
		state.front() && !state.failure(), "the arrival waits for the server");
	if (!state.front()) return 1;
	const auto decision = state.front()->id;
	CHECK((state.front()->kind == DedicatedCoopArrivalKind::MilitiaBattle) == militia, "a battle of the players, or of the militia");
	if (!militia)
	{
		NativePreBattlePreparation report;
		CHECK(PrepareDedicatedCoopArrivalBattle(decision, report) == Prepared::Prepared && report.involvedMercs == 2 && report.actions.autoResolve,
			"stock offers its autoresolve");
	}
	BesideTheWindow();
	if (!failures)
	{
		if (militia) Militia(state, decision, army);
		else if (leave) EverybodyLeaves(state, decision, ann, bob, army);
		else if (crowd) Crowd(state, decision);
		else if (captured || prisoner) Offer(state, decision, ann, bob, captured);
		else if (!atOnce) Mercs(state, decision, ann, bob, army);
		else
		{
			// The server stops in the middle: the battle is fought to its end and closed, so that a save is possible.
			Table table;
			CHECK(table.order(0, Order::Start, decision).outcome == Outcome::Applied && table.frame() && gpAR, "it begins");
			if (gpAR) Uneven();
			CHECK(FinishDedicatedCoopAutoResolve(table.failure) && !table.failure && !DedicatedCoopAutoResolveActive() && !state.size() && !gpAR,
				"the rest is fought at once, and nothing is left open");
		}
	}
	CHECK(GetPendingNewScreen() != MSG_BOX_SCREEN && !PauseStateLocked() && !IsJa2TacticalWorldLoaded(), "no box waits, and no sector is open");
	ResetDedicatedCoopAutoResolve();
	UnbindDedicatedCoopArrivalState(state);
	RemoveAllGroups(); GetJa2CampaignEventQueue().clear();
	std::error_code ignored; std::filesystem::remove_all(root, ignored);
	if (!failures) std::printf("co-op autoresolve (%s) passed\n", argc == 2 ? argv[1] + 2 : "mercs");
	return failures ? 1 : 0;
}
