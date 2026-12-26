#include "DedicatedCoopAutoResolve.h"

#include "Animation Data.h"
#include "Auto Resolve Coop.h"
#include "Auto Resolve Internal.h"
#include "CampaignMercenaryPolicy.h"
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCoopPlayers.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "mapscreen.h"
#include "Overhead Types.h"
#include "PreBattlePreparation.h"
#include "Queen Command.h"
#include "Soldier macros.h"
#include "Soldier Profile.h"
#include "strategicmap.h"
#include "TacticalActor.h"
#include "TacticalActorRobotics.h"
#include "TacticalEntityHost.h"
#include "Town Militia.h"
#include "PreBattle Interface.h"

#include <Multiplayer/CoopAutoResolve.h>

#include <algorithm>
#include <cstdio>
#include <string>

using namespace CoopSession;

namespace
{
using Kind = CoopAutoResolveKind;
using Order = CoopAutoResolveOrder;

// Nobody answers the enemy's offer: stock's "No", so that the other player can go on.
constexpr std::uint64_t SurrenderAnswerMilliseconds = 120000;

enum class Reply : std::uint8_t { Open, Fight, Surrender };

struct Fight
{
	std::uint64_t id = 0;
	// Nobody pressed Autoresolve: no merc can fight, and stock leaves it to this window.
	bool byItself = false;
	bool retreat = false;
	bool endTold = false;
	// Stock's Done button was pressed.
	bool done = false;
	std::uint64_t offeredAt = 0;
	std::vector<TacticalEntityId> mercs;
	std::vector<PeerIdentity> leaders;
	std::vector<Reply> replies;
};
Fight fight;
// A battle no player started was refused by the paced one: the old way settles it.
std::uint64_t notWatched = 0;

// Who asks, for the functions stock's code calls back.
PeerIdentity asking{};
bool Leads(const PeerIdentity& player, std::size_t merc) noexcept
{
	return !IsZero(player) && merc < fight.leaders.size() && fight.leaders[merc] == player;
}
std::wstring OthersMerc(std::size_t merc)
{
	if (IsZero(fight.leaders[merc])) return L"That merc belongs to the other player.";
	return L"That merc belongs to " + DedicatedCoopPlayerName(fight.leaders[merc]) + L".";
}
std::size_t IndexOf(const SOLDIERCELL* cell) noexcept { return static_cast<std::size_t>(cell - gpMercs); }
// The robot goes where the merc with its remote control goes.
std::size_t LeadingCell(std::size_t merc) noexcept
{
	if (!gpAR->pRobotCell || IndexOf(gpAR->pRobotCell) != merc) return merc;
	const TacticalActor* const controller = TacticalActorRobotics::controller(*gpAR->pRobotCell->pSoldier);
	for (std::size_t i = 0; controller && i < gpAR->ubMercs; ++i)
		if (gpMercs[i].pSoldier == controller) return i;
	return merc;
}
bool Stands(std::size_t merc) noexcept
{
	return gpMercs[merc].pSoldier->vitals().health() > 0 && !(gpMercs[merc].uiFlags & CELL_RETREATED);
}

Kind CellKind(const SOLDIERCELL& cell) noexcept
{
	const UINT32 flags = cell.uiFlags;
	if (flags & CELL_MERC) return flags & CELL_ROBOT ? Kind::Robot : flags & CELL_EPC ? Kind::Epc : Kind::Merc;
	if (flags & CELL_MILITIA) return Kind::Militia;
	if (flags & CELL_ELITE) return Kind::Elite;
	if (flags & CELL_ADMIN) return Kind::Administrator;
	if (flags & CELL_TANK) return Kind::Tank;
	if (flags & CELL_JEEP) return Kind::Jeep;
	if (flags & CELL_ENEMYROBOT) return Kind::EnemyRobot;
	if (flags & CELL_AF_CREATURE) return Kind::AdultFemale;
	if (flags & CELL_AM_CREATURE) return Kind::AdultMale;
	if (flags & CELL_YF_CREATURE) return Kind::YoungFemale;
	if (flags & CELL_YM_CREATURE) return Kind::YoungMale;
	if (flags & CELL_BLOODCAT) return Kind::Bloodcat;
	if (flags & CELL_ZOMBIE) return Kind::Zombie;
	if (flags & CELL_BANDIT) return Kind::Bandit;
	return Kind::Troop;
}

CoopAutoResolveOther OtherOf(const SOLDIERCELL& cell)
{
	const TacticalActor& soldier = *cell.pSoldier;
	CoopAutoResolveOther other;
	other.cell = CellKind(cell);
	// Stock's enemy robots have a face of their own, wherever they stand.
	other.soldier = ENEMYROBOT(cell.pSoldier) ? Kind::EnemyRobot :
		other.cell == Kind::EnemyRobot ? Kind::Troop : other.cell;
	other.face = static_cast<std::uint8_t>(cell.usIndex);
	if (other.soldier == Kind::EnemyRobot) // stock reuses the face of Madlab's robot
		other.face = gMercProfiles[CampaignMercenaryPolicy(GetGameContext().capabilities()).profile(
			CampaignProfileCode::Role::Robot)].ubFaceIndex;
	other.body = soldier.identity().bodyType();
	other.voice = static_cast<std::uint8_t>((std::max)(0, static_cast<int>(soldier.dialogue().battleSoundSet())));
	return other;
}

CoopAutoResolveFight FightPage(const PeerIdentity& player)
{
	CoopAutoResolveFight page;
	page.fight = fight.id;
	page.x = gpAR->ubSectorX; page.y = gpAR->ubSectorY;
	page.encounterCode = static_cast<std::uint8_t>(GetEnemyEncounterCode());
	page.militiaCount = gpAR->ubCivs; page.enemyCount = gpAR->ubEnemies;
	bool leads = false;
	for (std::size_t i = 0; i < gpAR->ubMercs && i < MaximumCoopAutoResolveMercs; ++i)
	{
		const TacticalActor& soldier = *gpMercs[i].pSoldier;
		CoopAutoResolveMerc merc;
		merc.slot = fight.mercs[i].slot; merc.incarnation = fight.mercs[i].incarnation;
		merc.kind = CellKind(gpMercs[i]);
		merc.profile = soldier.identity().profile();
		const auto& profile = gMercProfiles[merc.profile];
		merc.face = profile.ubFaceIndex;
		merc.imp = profile.Type == PROFILETYPE_IMP;
		merc.body = soldier.identity().bodyType();
		merc.voice = static_cast<std::uint16_t>(profile.usVoiceIndex);
		merc.mine = Leads(player, LeadingCell(i));
		merc.name = soldier.identity().name();
		merc.name.resize((std::min)(merc.name.size(), MaximumCoopAutoResolveName));
		leads = leads || merc.mine;
		page.mercs.push_back(std::move(merc));
	}
	for (std::size_t i = 0; i < gpAR->ubCivs && i < MaximumCoopAutoResolveMilitia; ++i) page.militia.push_back(OtherOf(gpCivs[i]));
	for (std::size_t i = 0; i < gpAR->ubEnemies && i < MaximumCoopAutoResolveEnemies; ++i) page.enemies.push_back(OtherOf(gpEnemies[i]));
	// CreateAutoResolveButtons: mercs to call back, or militia that may be sent about.
	page.retreat = gpAR->ubMercs ? leads && fight.retreat :
		gpAR->ubCivs && CanGiveStrategicMilitiaMoveOrder(gpAR->ubSectorX, gpAR->ubSectorY);
	return page;
}

CoopAutoResolveCell CellOf(const SOLDIERCELL& cell, NativePacedBattleTeam team, std::size_t index) noexcept
{
	CoopAutoResolveCell out;
	out.life = static_cast<std::uint8_t>((std::max)(0, static_cast<int>(cell.pSoldier->vitals().health())));
	out.lifeMax = static_cast<std::uint8_t>((std::max)(0, static_cast<int>(cell.pSoldier->vitals().maximumHealth())));
	if (cell.uiFlags & CELL_RETREATING) out.flags |= CoopAutoResolveCell::Retreating;
	if (cell.uiFlags & CELL_RETREATED) out.flags |= CoopAutoResolveCell::Retreated;
	if (cell.uiFlags & CELL_SURRENDERED) out.flags |= CoopAutoResolveCell::LaidDownArms;
	out.hits = PacedBattleHits(team, static_cast<INT32>(index));
	return out;
}

CoopAutoResolveState StatePage(const PeerIdentity& player)
{
	CoopAutoResolveState page;
	page.fight = fight.id;
	page.status = static_cast<CoopAutoResolveStatus>(gpAR->ubBattleStatus);
	page.speed = static_cast<CoopAutoResolveSpeed>(PacedBattleSpeed());
	page.paused = gpAR->fPaused != FALSE;
	page.surrenderOffered = gpAR->fPendingSurrender != FALSE;
	for (std::size_t i = 0; page.surrenderOffered && i < fight.replies.size(); ++i)
		page.surrenderAsked = page.surrenderAsked || (Leads(player, i) && Stands(i) && fight.replies[i] == Reply::Open);
	page.bandage = static_cast<CoopAutoResolveBandage>(PacedBattleBandage());
	page.aliveMercs = gpAR->ubAliveMercs; page.aliveMilitia = gpAR->ubAliveCivs; page.aliveEnemies = gpAR->ubAliveEnemies;
	if (gpAR->ubBattleStatus != BATTLE_IN_PROGRESS) page.elapsedMilliseconds = gpAR->uiTotalElapsedBattleTimeInMilliseconds;
	for (std::size_t i = 0; i < gpAR->ubMercs && i < MaximumCoopAutoResolveMercs; ++i)
	{
		TacticalActor& soldier = *gpMercs[i].pSoldier;
		CoopAutoResolveMercState merc;
		merc.cell = CellOf(gpMercs[i], NativePacedBattleTeam::Mercs, i);
		merc.bleeding = static_cast<std::uint8_t>((std::max)(0, static_cast<int>(soldier.vitals().bleeding())));
		merc.breathMax = static_cast<std::uint8_t>((std::max)(0, static_cast<int>(soldier.vitals().maximumBreath())));
		merc.morale = static_cast<std::uint8_t>((std::max)(0, static_cast<int>(soldier.morale().morale())));
		page.mercs.push_back(merc);
	}
	for (std::size_t i = 0; i < gpAR->ubCivs && i < MaximumCoopAutoResolveMilitia; ++i)
		page.militia.push_back(CellOf(gpCivs[i], NativePacedBattleTeam::Militia, i));
	for (std::size_t i = 0; i < gpAR->ubEnemies && i < MaximumCoopAutoResolveEnemies; ++i)
		page.enemies.push_back(CellOf(gpEnemies[i], NativePacedBattleTeam::Enemies, i));
	return page;
}

CoopAutoResolveSounds SoundPage()
{
	CoopAutoResolveSounds page;
	page.fight = fight.id;
	page.newest = NewestPacedBattleSound();
	static_assert(PACED_BATTLE_SOUNDS == MaximumCoopAutoResolveSounds);
	NativePacedBattleSound sounds[PACED_BATTLE_SOUNDS];
	const std::size_t count = CopyPacedBattleSounds(sounds);
	for (std::size_t i = 0; i < count; ++i)
		page.sounds.push_back({sounds[i].uiNumber, static_cast<CoopAutoResolveSoundKind>(sounds[i].kind), sounds[i].usSound,
			sounds[i].ubCell, sounds[i].ubVolume});
	return page;
}

bool Fighting() noexcept { return fight.id && IsPacedBattleActive() && gpAR; }

void Adopt(std::uint64_t id)
{
	fight = {};
	fight.id = id;
	fight.retreat = NativeBattleMercsCanRetreat();
	for (std::size_t i = 0; i < gpAR->ubMercs; ++i)
		fight.mercs.push_back(GetJa2TacticalEntityId(*gpMercs[i].pSoldier));
	fight.leaders.resize(fight.mercs.size());
	std::printf("[dedicated] autoresolve started: id=%llu; sector=%u,%u; mercs=%u; militia=%u; enemies=%u\n",
		static_cast<unsigned long long>(id), unsigned(gpAR->ubSectorX), unsigned(gpAR->ubSectorY), unsigned(gpAR->ubMercs),
		unsigned(gpAR->ubCivs), unsigned(gpAR->ubEnemies));
	std::fflush(stdout);
}

void AskAboutSurrender(std::uint64_t now)
{
	if (!gpAR->fPendingSurrender) { fight.offeredAt = 0; return; }
	if (!fight.offeredAt)
	{
		fight.offeredAt = now ? now : 1;
		fight.replies.assign(fight.mercs.size(), Reply::Open);
		std::printf("[dedicated] autoresolve: the enemy offers to take prisoners\n");
		std::fflush(stdout);
	}
	bool open = false;
	for (std::size_t i = 0; i < fight.replies.size(); ++i)
	{
		if (now - fight.offeredAt >= SurrenderAnswerMilliseconds && fight.replies[i] == Reply::Open) fight.replies[i] = Reply::Fight;
		open = open || (fight.replies[i] == Reply::Open && Stands(i));
	}
	if (open) return;
	LayDownArmsInPacedBattle([](INT32 cell) -> BOOLEAN {
		return static_cast<std::size_t>(cell) < fight.replies.size() && fight.replies[cell] == Reply::Surrender;
	});
	EndPacedBattleSurrenderOffer();
	fight.offeredAt = 0;
}

// Stock's Done button, and what its map screen does next.
bool Close(const char*& failure)
{
	DedicatedCoopMilitiaBattleOutcome outcome;
	const auto result = CloseDedicatedCoopArrivalFight(fight.id, outcome);
	if (result == DedicatedCoopMilitiaBattleResult::NativeContextUnavailable) return true; // the next frame
	if (result != DedicatedCoopMilitiaBattleResult::Resolved)
	{
		failure = "autoresolve could not be closed";
		return false;
	}
	std::printf("[dedicated] autoresolve closed: id=%llu; sector=%u,%u; outcome=%s; mercs=%u; mercs_killed=%u; militia=%u; militia_lost=%u; enemies=%u; enemies_killed=%u; battle_seconds=%u; sector_lost=%u\n",
		static_cast<unsigned long long>(fight.id), unsigned(outcome.x), unsigned(outcome.y),
		outcome.held ? "won" : outcome.captured ? "captured" : "lost or left", unsigned(outcome.mercs), unsigned(outcome.mercsKilled),
		unsigned(outcome.militia), unsigned(outcome.militiaLost), unsigned(outcome.enemies), unsigned(outcome.enemiesKilled),
		outcome.battleSeconds, unsigned(outcome.sectorLost));
	// The same line as for a battle that nobody watched.
	if (fight.byItself)
		std::printf("[dedicated] militia battle autoresolved: sector=%u,%u; outcome=%s; militia=%u; militia_lost=%u; enemies=%u; enemies_killed=%u; battle_seconds=%u; sector_lost=%u; mercs=%u; mercs_killed=%u\n",
			unsigned(outcome.x), unsigned(outcome.y), outcome.held ? "held" : outcome.captured ? "captured" : "defeated",
			unsigned(outcome.militia), unsigned(outcome.militiaLost), unsigned(outcome.enemies), unsigned(outcome.enemiesKilled),
			outcome.battleSeconds, unsigned(outcome.sectorLost), unsigned(outcome.mercs), unsigned(outcome.mercsKilled));
	std::fflush(stdout);
	fight = {};
	try { ApplyHeadlessAutoResolveSectorLoss(); }
	catch (...) { failure = "the loss of the sector threw"; return false; }
	return true;
}

CoopBookAnswer Answer(CoopBookOutcome outcome, const wchar_t* text = nullptr) { return MakeCoopBookAnswer(outcome, text); }

CoopBookAnswer Start(const CoopBookView& view, std::uint64_t decision)
{
	if (fight.id == decision) return Answer(CoopBookOutcome::Applied); // the other player was first
	if (!view.strategic || fight.id || DedicatedCoopBattleNoticePending() || DedicatedCoopMeanwhilePending())
		return Answer(CoopBookOutcome::NotNow);
	switch (BeginDedicatedCoopArrivalFight(decision))
	{
		case DedicatedCoopArrivalFightResult::Started: Adopt(decision); return Answer(CoopBookOutcome::Applied);
		case DedicatedCoopArrivalFightResult::NotPending:
		case DedicatedCoopArrivalFightResult::StaleDecision: return Answer(CoopBookOutcome::Stale);
		case DedicatedCoopArrivalFightResult::NotOffered:
			return Answer(CoopBookOutcome::Refused, L"This battle cannot be fought by itself: go to the sector.");
		case DedicatedCoopArrivalFightResult::GroupChanged:
			return Answer(CoopBookOutcome::Refused, L"The squads in this battle changed.");
		default: return Answer(CoopBookOutcome::NotNow);
	}
}

CoopBookAnswer Retreat(const CoopBookView& view)
{
	const bool militiaMayGo = gGameExternalOptions.fMilitiaStrategicCommand &&
		(gpAR->ubMercs || CanGiveStrategicMilitiaMoveOrder(gpAR->ubSectorX, gpAR->ubSectorY));
	bool leads = false, others = false;
	for (std::size_t i = 0; i < gpAR->ubMercs; ++i)
	{
		if (!Stands(i)) continue;
		if (Leads(view.player, LeadingCell(i))) leads = true;
		else if (!(gpMercs[i].uiFlags & CELL_RETREATING)) others = true;
	}
	if (gpAR->ubMercs && !leads && others) return Answer(CoopBookOutcome::Refused, L"None of your mercs is in this battle.");
	if (gpAR->ubMercs && !fight.retreat) return Answer(CoopBookOutcome::Refused, L"There is no way out for them.");
	if (!gpAR->ubMercs && !militiaMayGo) return Answer(CoopBookOutcome::Refused, L"The militia stay where they are.");
	// Stock sends the militia away with the mercs. They stay with the other player's.
	asking = view.player;
	RetreatFromAutoResolve([](const SOLDIERCELL* cell) -> BOOLEAN { return Leads(asking, LeadingCell(IndexOf(cell))); },
		militiaMayGo && !others);
	return Answer(CoopBookOutcome::Applied);
}

CoopBookAnswer RetreatOne(const CoopBookView& view, const CoopAutoResolveRequest& request)
{
	const TacticalEntityId wanted{request.slot, request.incarnation};
	const auto at = std::find(fight.mercs.begin(), fight.mercs.end(), wanted);
	if (at == fight.mercs.end()) return Answer(CoopBookOutcome::Stale);
	const auto index = static_cast<std::size_t>(at - fight.mercs.begin());
	if (gpAR->pRobotCell && IndexOf(gpAR->pRobotCell) == index)
		return Answer(CoopBookOutcome::Refused, L"The robot goes with the merc who has the remote control.");
	if (!Leads(view.player, index)) return Answer(CoopBookOutcome::Refused, OthersMerc(index).c_str());
	if (gpMercs[index].pSoldier->vitals().health() < OKLIFE || !Stands(index))
		return Answer(CoopBookOutcome::Refused, L"That merc cannot retreat.");
	if (!fight.retreat) return Answer(CoopBookOutcome::Refused, L"There is no way out for them.");
	RetreatMercFromAutoResolve(&gpMercs[index]);
	return Answer(CoopBookOutcome::Applied);
}

CoopBookAnswer Surrender(const CoopBookView& view, bool yes)
{
	if (!gpAR->fPendingSurrender || fight.replies.size() != fight.mercs.size()) return Answer(CoopBookOutcome::Stale);
	bool asked = false;
	for (std::size_t i = 0; i < fight.replies.size(); ++i)
	{
		if (!Leads(view.player, i) || !Stands(i) || fight.replies[i] != Reply::Open) continue;
		fight.replies[i] = yes ? Reply::Surrender : Reply::Fight;
		asked = true;
	}
	return Answer(asked ? CoopBookOutcome::Applied : CoopBookOutcome::Stale);
}
}

bool DedicatedCoopAutoResolveActive() noexcept { return fight.id != 0; }

void ResetDedicatedCoopAutoResolve() noexcept { fight = {}; notWatched = 0; }

bool UpdateDedicatedCoopAutoResolve(const DedicatedCoopAutoResolveFrame& frame, const char*& failure) noexcept
{
	try
	{
		if (!fight.id)
		{
			// Stock opens its window by itself when only militia fight.
			const std::uint64_t decision = frame.militiaBattle;
			if (frame.mayBegin && !frame.players.empty() && decision && decision != notWatched)
			{
				if (BeginDedicatedCoopArrivalFight(decision) == DedicatedCoopArrivalFightResult::Started) { Adopt(decision); fight.byItself = true; }
				else notWatched = decision;
			}
			if (!fight.id) return true;
		}
		if (!Fighting())
		{
			failure = "autoresolve was lost";
			return false;
		}
		auto leaders = frame.leaders ? frame.leaders(fight.mercs) : std::vector<PeerIdentity>{};
		leaders.resize(fight.mercs.size());
		fight.leaders = std::move(leaders);
		if (fight.done) return Close(failure);
		// Nobody sees it: the battle waits for them.
		if (frame.players.empty()) return true;
		AskAboutSurrender(frame.nowMilliseconds);
		StepPacedBattle(frame.nowMilliseconds);
		if (gfHeadlessAutoResolveStalled)
		{
			failure = "neither side can win the autoresolved battle";
			return false;
		}
		if (gpAR->ubBattleStatus != BATTLE_IN_PROGRESS && !fight.endTold)
		{
			fight.endTold = true;
			std::printf("[dedicated] autoresolve over: id=%llu; status=%u; waiting for Done\n",
				static_cast<unsigned long long>(fight.id), unsigned(gpAR->ubBattleStatus));
			std::fflush(stdout);
		}
		return true;
	}
	catch (...)
	{
		failure = "autoresolve threw";
		return false;
	}
}

bool FinishDedicatedCoopAutoResolve(const char*& failure) noexcept
{
	try
	{
		if (!Fighting()) return true;
		if (!FinishPacedBattleAtOnce())
		{
			failure = "neither side can win the autoresolved battle";
			return false;
		}
		return Close(failure);
	}
	catch (...)
	{
		failure = "autoresolve threw";
		return false;
	}
}

void WriteDedicatedCoopAutoResolve(const CoopBookView& view, CoopBookPublisher& book)
{
	if (!Fighting())
	{
		book.truncate(CoopBookChapter::AutoResolve, 0);
		return;
	}
	CoopBookWriter who, state, sounds;
	WriteCoopAutoResolveFight(who, FightPage(view.player));
	WriteCoopAutoResolveState(state, StatePage(view.player));
	WriteCoopAutoResolveSounds(sounds, SoundPage());
	(void)book.write(CoopBookChapter::AutoResolve, CoopAutoResolveFightPage, who.bytes());
	(void)book.write(CoopBookChapter::AutoResolve, CoopAutoResolveStatePage, state.bytes());
	(void)book.write(CoopBookChapter::AutoResolve, CoopAutoResolveSoundPage, sounds.bytes());
}

CoopBookAnswer OrderDedicatedCoopAutoResolve(const CoopBookView& view, const CoopBookOrder& order)
{
	const unsigned number = order.kind & 15u;
	if (number > static_cast<unsigned>(Order::Last)) return Answer(CoopBookOutcome::Invalid);
	const Order wanted = static_cast<Order>(number);
	CoopBookReader from(order.bytes);
	CoopAutoResolveRequest request;
	if (!ReadCoopAutoResolveRequest(from, wanted, request)) return Answer(CoopBookOutcome::Invalid);
	if (wanted == Order::Start) return Start(view, request.fight);
	if (!Fighting() || fight.done || request.fight != fight.id) return Answer(CoopBookOutcome::Stale);
	const bool over = gpAR->ubBattleStatus != BATTLE_IN_PROGRESS;
	if (wanted == Order::Done)
	{
		if (!over) return Answer(CoopBookOutcome::Stale);
		fight.done = true; // closed in the next frame, when no order is under way
		return Answer(CoopBookOutcome::Applied);
	}
	if (wanted == Order::Bandage)
	{
		if (PacedBattleBandage() != NativePacedBattleBandage::Allowed) return Answer(CoopBookOutcome::Stale);
		// 1: everybody was bandaged. The client shows stock's box.
		return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, BandageAfterPacedBattle() ? 1 : 2);
	}
	if (over) return Answer(CoopBookOutcome::Stale);
	if (wanted == Order::Surrender) return Surrender(view, request.yes);
	// The enemy waits for an answer first, as stock hides these buttons then.
	if (gpAR->fPendingSurrender) return Answer(CoopBookOutcome::NotNow);
	switch (wanted)
	{
		case Order::Pause: PausePacedBattle(); break;
		case Order::Play: PlayPacedBattle(NativePacedBattleSpeed::Play); break;
		case Order::Fast: PlayPacedBattle(NativePacedBattleSpeed::Fast); break;
		case Order::Finish: PlayPacedBattle(NativePacedBattleSpeed::Finish); break;
		case Order::RetreatAll: return Retreat(view);
		case Order::RetreatMerc: return RetreatOne(view, request);
		default: return Answer(CoopBookOutcome::Invalid);
	}
	return Answer(CoopBookOutcome::Applied);
}
