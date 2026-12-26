#include "DedicatedCoopSquadOrders.h"

#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCoopNativePrompt.h"
#include "DedicatedCoopPlayerPause.h"
#include "DedicatedCoopSurrender.h"
#include "DedicatedCoopTacticalHost.h"

#include "ai.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "GameSettings.h"
#include "Grid Direction.h"
#include "Handle UI.h"
#include "Interface.h"
#include "interface Dialogue.h"
#include "Isometric Utils.h"
#include "LOS.h"
#include "Map Screen Interface.h"
#include "Militia Control.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "Simulation Commands.h"
#include "Soldier Add.h"
#include "soldier tile.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorEvents.h"
#include "TacticalActorMobility.h"
#include "TacticalActorRadio.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "worlddef.h"
#include "worldman.h"

#include <Multiplayer/CoopSquadSpread.h>

#include <algorithm>
#include <chrono>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

// Stock's own, without a header.
void MilitiaControlMenuBtnCallBack(MOUSE_REGION* region, INT32 reason);
void ToggleTurnMode();
void HandleTBEnterTurnbased(void);
void HandleTBToggleSneak(void);
void ReloadWeaponsLikeReloadAll(TacticalActor* const* soldiers, std::size_t soldierCount);

static_assert(static_cast<int>(CoopMilitiaLine::Attack) == MILCON_MENU_ATTACK &&
	static_cast<int>(CoopMilitiaLine::MoveTo) == MILCON_MENU_MOVE_TO &&
	static_cast<int>(CoopMilitiaLine::AllAttack) == MILCON_MENU_ALL_ATTACK &&
	static_cast<int>(CoopMilitiaLine::AllTakeCover) == MILCON_MENU_ALL_TAKE_COVER &&
	static_cast<int>(CoopMilitiaLine::Cancel) == MILCON_MENU_CANCEL &&
	static_cast<int>(CoopMilitiaLine::Count) == MAX_MILCON_STRING_COUNT, "the lines must follow stock's militia menu");

namespace
{
using Reason = CoopTacticalIntentReceiptReason;
using Time = std::chrono::steady_clock::time_point;

DedicatedCoopTacticalHost* host = nullptr;

// The last group order of each player that somebody could not carry out.
std::map<PeerIdentity, CoopSquadResultPage> results;

// Stock plans through its own people and lets a merc wait behind the one in front. Here a
// path is refused while somebody stands in it: whoever is only behind the rest of the
// group is asked again until the way is clear.
struct Waiting
{
	PeerIdentity player{};
	TacticalEntityId merc;
	std::uint64_t world = 0;
	std::int32_t stood = 0, tile = 0;
	std::uint16_t movement = 0;
	std::uint32_t ownOrders = 0;
	Time next{}, until{};
};
std::vector<Waiting> waiting;
constexpr auto WaitingStep = std::chrono::milliseconds(500);
constexpr auto WaitingLimit = std::chrono::seconds(6);

// A few more tiles than mercs, for whoever cannot reach the one they were given.
constexpr std::size_t SpareTiles = 6;
constexpr std::size_t MostTriedTiles = 3;

void Remember(const PeerIdentity& player, CoopGroupAction action, std::vector<CoopSquadRefusal> refused)
{
	if (refused.empty()) return;
	CoopSquadResultPage& page = results[player];
	++page.serial;
	page.action = action;
	page.refused = std::move(refused);
}

void Forget(const TacticalEntityId& merc)
{
	waiting.erase(std::remove_if(waiting.begin(), waiting.end(),
		[&](const Waiting& one) { return one.merc == merc; }), waiting.end());
}

CoopSquadReason ReasonFor(Reason reason) noexcept
{
	switch (reason)
	{
		case Reason::NoPath: return CoopSquadReason::NoPath;
		case Reason::NotEnoughPoints: return CoopSquadReason::TooFewPoints;
		case Reason::NoStanceChange: return CoopSquadReason::NoRoom;
		case Reason::ActorUnavailable:
		case Reason::ActorNotOwned:
		case Reason::WrongTeam: return CoopSquadReason::Unavailable;
		case Reason::UnavailableContext:
		case Reason::QueueUnavailable:
		case Reason::InboxCapacityReached: return CoopSquadReason::NotNow;
		default: return CoopSquadReason::NotPossible;
	}
}

// The players' time to give orders: real time, or their turn with nothing under way.
bool PlayersMayOrder(const CoopBookView& view) noexcept
{
	return view.tactical && host != nullptr && IsJa2TacticalWorldLoaded() &&
		(!IsJa2TacticalTurnBasedCombat() || GetJa2TacticalCurrentTeam() == gbPlayerNum) &&
		GetJa2PendingTacticalCombatActions() == 0 &&
		CaptureJa2TacticalInterruptProjection().phase != Ja2TacticalInterruptPhase::Resolving;
}

// The same for what happens at once. During a pause the world stands still.
bool PlayersMayAct(const CoopBookView& view) noexcept
{
	return !DedicatedCoopPlayersPaused() && PlayersMayOrder(view);
}

TacticalActor* OwnMerc(const CoopBookView& view, const TacticalEntityId& id) noexcept
{
	TacticalActor* const merc = view.controls(id) ? ResolveJa2TacticalEntity(id) : nullptr;
	return merc && merc->roster().active() && merc->roster().inSector() && merc->vitals().health() >= OKLIFE &&
		!merc->collapseState().tactical() ? merc : nullptr;
}

bool MayActNow(const TacticalEntityId& id) noexcept
{
	return CaptureJa2TacticalInterruptProjection().phase != Ja2TacticalInterruptPhase::Active ||
		IsJa2TacticalInterruptActorEligible(id);
}

struct Member
{
	TacticalEntityId id;
	TacticalActor* merc = nullptr;
};

bool CanStep(std::int32_t to, int direction, std::int8_t level) noexcept
{
	if (TileIsOutOfBounds(to)) return false;
	const UINT8 cost = gubWorldMovementCosts[to][direction][level];
	return cost != TRAVELCOST_NONE && cost <= TRAVELCOST_KNEEDEEP;
}

std::uint16_t WayOfWalking(TacticalActor& merc, bool run) noexcept
{
	// Stock runs from a standing merc only, as the player's own order does.
	const std::uint16_t state = merc.animationPlayback().state();
	const bool stands = state < NUMANIMATIONSTATES && gAnimControl[state].ubEndHeight == ANIM_STAND;
	return run && stands ? static_cast<std::uint16_t>(RUNNING) : TacticalActorMobility::movementStateForCurrentStance(merc);
}

bool Moves(const TacticalActor& merc) noexcept
{
	const std::uint16_t state = merc.animationPlayback().state();
	return state < NUMANIMATIONSTATES && (gAnimControl[state].uiFlags & ANIM_MOVING) != 0;
}

// Whether only their own people are in the way.
bool OnlyPeopleInTheWay(TacticalActor& merc, std::int32_t tile, std::uint16_t movement) noexcept
{
	return FindBestPath(&merc, tile, merc.position().level(), static_cast<INT16>(movement), NO_COPYROUTE, PATH_THROUGH_PEOPLE) != 0;
}

std::size_t MoveGroup(const CoopBookView& view, const CoopGroupOrder& group, const std::vector<Member>& all,
	std::vector<CoopSquadRefusal>& refused)
{
	std::vector<Member> members;
	std::vector<std::int32_t> stands;
	for (const Member& member : all)
	{
		// Stock's move of the whole squad lets the sleepers lie.
		if ((group.mode & CoopGroupMode::LeaveSleepers) && member.merc->assignment().isAsleep()) continue;
		if (member.merc->position().level() != group.level)
		{
			refused.push_back({member.id, CoopSquadReason::NoPath});
			continue;
		}
		members.push_back(member);
		stands.push_back(member.merc->position().gridNo());
	}
	if (members.empty()) return 0;

	const std::int8_t level = group.level;
	const auto step = [&](std::int32_t, std::int32_t to, int direction) { return CanStep(to, direction, level); };
	std::vector<std::int32_t> taken;
	const auto room = [&](std::int32_t tile) {
		if (TileIsOutOfBounds(tile) || !IsLocationSittableExcludingPeople(tile, level != 0) ||
			std::find(taken.begin(), taken.end(), tile) != taken.end()) return false;
		// Nobody is sent onto a mine the squad knows of, but for the player's own click on
		// it. One they don't know of is not hinted at.
		if (tile != group.tile && (GetMapElement(tile).uiFlags & MAPELEMENT_PLAYER_MINE_PRESENT)) return false;
		const SoldierID there = WhoIsThere2(tile, level);
		if (there == NOBODY) return true;
		// Nor does it give away somebody the squad doesn't see (NewOKDestination).
		const TacticalActor* const person = GetJa2SoldierRepository().resolve(there.i);
		return (person && person->awareness().visibility() < 0) ||
			std::any_of(members.begin(), members.end(), [&](const Member& member) {
				return member.merc->identity().id() == there;
			});
	};

	std::vector<std::int32_t> given, spare;
	if (group.mode & CoopGroupMode::Formation)
	{
		given = CoopFormationTiles(stands, group.tile, WORLD_COLS, WORLD_ROWS);
		for (std::int32_t& tile : given)
		{
			// A place nobody can take: the nearest one, as stock looks around it.
			const auto closest = CoopSpreadTiles(tile < 0 ? group.tile : tile, WORLD_COLS, WORLD_ROWS, 1, step, room);
			tile = closest.empty() ? -1 : closest.front();
			if (tile >= 0) taken.push_back(tile);
		}
	}
	else
	{
		const auto tiles = CoopSpreadTiles(group.tile, WORLD_COLS, WORLD_ROWS, members.size() + SpareTiles, step, room);
		given = CoopSpreadMercs(stands, tiles, WORLD_COLS);
		if (tiles.size() > members.size())
			spare.assign(tiles.begin() + static_cast<std::ptrdiff_t>(members.size()), tiles.end());
	}

	std::size_t done = 0;
	const bool run = (group.mode & CoopGroupMode::Run) != 0;
	for (std::size_t i = 0; i < members.size(); ++i)
	{
		TacticalActor& merc = *members[i].merc;
		const std::uint16_t movement = WayOfWalking(merc, run);
		Reason reason = Reason::NoPath;
		std::int32_t tile = given[i];
		// There already, or on the way there.
		if (tile >= 0 && tile == (Moves(merc) ? merc.pathing().finalDestinationGrid() : stands[i])) { ++done; continue; }
		for (std::size_t tried = 0; tile >= 0 && tried < MostTriedTiles; ++tried)
		{
			reason = host->orderOneOfMany(view.player, members[i].id, MoveTacticalIntent{tile, movement, false, false});
			if (reason != Reason::NoPath || spare.empty() || OnlyPeopleInTheWay(merc, tile, movement)) break;
			tile = spare.front();
			spare.erase(spare.begin());
		}
		if (reason == Reason::None) { ++done; continue; }
		if (reason == Reason::NoPath && tile >= 0 && members.size() > 1 && OnlyPeopleInTheWay(merc, tile, movement))
		{
			const Time now = DedicatedCoopGameNow();
			waiting.push_back({view.player, members[i].id, view.worldGeneration, stands[i], tile, movement,
				host->ownOrders(members[i].id), now + WaitingStep, now + WaitingLimit});
			++done;
			continue;
		}
		refused.push_back({members[i].id, ReasonFor(reason)});
	}
	return done;
}

// Whoever waited for the others to make room.
void ServeWaiting(const CoopBookView& view)
{
	if (waiting.empty() || host == nullptr || DedicatedCoopPlayersPaused()) return;
	std::vector<CoopSquadRefusal> refused;
	const Time now = DedicatedCoopGameNow();
	const bool mayAct = PlayersMayAct(view);
	std::vector<Waiting> kept;
	for (Waiting& one : waiting)
	{
		if (one.player != view.player) { kept.push_back(one); continue; }
		TacticalActor* const merc = view.tactical && one.world == view.worldGeneration ? OwnMerc(view, one.merc) : nullptr;
		// Another order, turns that began, or somebody moved them: this one is over, and
		// nobody needs to hear it.
		if (!merc || IsJa2TacticalTurnBasedCombat() || host->ownOrders(one.merc) != one.ownOrders || merc->position().gridNo() != one.stood) continue;
		const CoopSquadWait step = CoopSquadWaitStep(now, one.next, WaitingLimit);
		if (step == CoopSquadWait::Forget) continue;
		if (step == CoopSquadWait::Wait) { kept.push_back(one); continue; }
		const Reason reason = mayAct ? host->orderOneOfMany(one.player, one.merc,
			MoveTacticalIntent{one.tile, one.movement, false, false}) : Reason::NoPath;
		if (reason == Reason::None) continue;
		if (reason == Reason::NoPath && now < one.until)
		{
			one.next = now + WaitingStep;
			kept.push_back(one);
			continue;
		}
		refused.push_back({one.merc, ReasonFor(reason)});
	}
	waiting = std::move(kept);
	Remember(view.player, CoopGroupAction::Move, std::move(refused));
}

// The person this player is in the campaign: their I.M.P. merc, when they lead one.
std::wstring PlayerName(const CoopBookView& view)
{
	for (const TacticalEntityId& id : view.mercs)
	{
		const TacticalActor* const merc = ResolveJa2TacticalEntity(id);
		if (merc && merc->employment().mercenaryType() == MERC_TYPE__PLAYER_CHARACTER) return merc->identity().name();
	}
	return {};
}

// Stock's functions about the selected merc, for one who is not selected on the server.
class SelectedMerc
{
public:
	explicit SelectedMerc(TacticalActor& merc) noexcept : before_(gusSelectedSoldier), level_(gsInterfaceLevel),
		event_(guiPendingOverrideEvent)
	{
		gusSelectedSoldier = merc.identity().id();
	}
	~SelectedMerc()
	{
		gusSelectedSoldier = before_;
		gsInterfaceLevel = level_;
		guiPendingOverrideEvent = event_;
		fShowMilitiaControlMenu = FALSE;
		ClearMilitiaControlTarget();
	}
	SelectedMerc(const SelectedMerc&) = delete;
	SelectedMerc& operator=(const SelectedMerc&) = delete;
private:
	SoldierID before_;
	INT16 level_;
	UINT32 event_;
};

// HandleTalkInit and startConversation: what the militia menu needs before it opens.
CoopSquadReason MilitiaHears(const CoopBookView& view, const TacticalEntityId& mercId, const TacticalEntityId& militiaId,
	TacticalActor*& merc, TacticalActor*& militia, std::uint32_t& may)
{
	merc = OwnMerc(view, mercId);
	militia = ResolveJa2TacticalEntity(militiaId);
	if (!merc || !militia || !militia->roster().active() || !militia->roster().inSector() ||
		militia->roster().team() != MILITIA_TEAM || militia->roster().side() != merc->roster().side())
		return CoopSquadReason::Unavailable;
	if (!gGameExternalOptions.fAllowTacticalMilitiaCommand) return CoopSquadReason::NotPossible;
	if (!MayActNow(mercId)) return CoopSquadReason::NotNow;
	SelectedMerc selected(*merc);
	const bool radio = CheckIfRadioIsEquipped() != FALSE;
	const bool sees = SoldierToSoldierLineOfSightTest(merc, militia, TRUE, CALC_FROM_ALL_DIRS) != 0;
	if (!radio && !sees) return CoopSquadReason::NoAnswer;
	if (militia->vitals().health() < OKLIFE || militia->collapseState().tactical()) return CoopSquadReason::Speechless;
	if (!radio && PythSpacesAway(merc->position().gridNo(), militia->position().gridNo()) > TACTICAL_RANGE)
		return CoopSquadReason::TooFar;
	if (!EnoughPoints(merc, APBPConstants[AP_TALK], 0, FALSE)) return CoopSquadReason::TooFewPoints;
	may = (sees || TacticalActorRadio::canUse(*merc) ? CoopMilitiaMay::Hear : 0) | (radio ? CoopMilitiaMay::Radio : 0) |
		(IsJa2TacticalTurnBasedCombat() ? 0 : CoopMilitiaMay::MoveTo);
	return CoopSquadReason::None;
}

CoopBookAnswer Refuse(CoopSquadReason reason)
{
	return MakeCoopBookAnswer(CoopBookOutcome::Refused, nullptr, static_cast<std::uint32_t>(reason));
}
}

DedicatedCoopSquadHostLease::DedicatedCoopSquadHostLease(DedicatedCoopTacticalHost& lent) noexcept
{
	host = &lent;
}

DedicatedCoopSquadHostLease::~DedicatedCoopSquadHostLease()
{
	host = nullptr;
}

CoopBookAnswer RunDedicatedCoopGroupOrder(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopGroupOrder group;
	if (!ReadCoopGroupOrder(order.bytes, group)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	// An order that a pause overtook waits in the queue, as a single merc's order does, and
	// runs when the game goes on. Shift+R loads at once, so it can't wait there.
	if (!PlayersMayOrder(view) || (group.action == CoopGroupAction::Reload && DedicatedCoopPlayersPaused()))
		return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	if ((group.action == CoopGroupAction::Move || group.action == CoopGroupAction::Look) && TileIsOutOfBounds(group.tile))
		return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	// Stock's group exists in real time only, but for the two keys of the whole squad. Turns
	// began while this order was on its way, and nobody meant to spend everybody's points.
	// One merc alone lies down in turns too (X).
	if (IsJa2TacticalTurnBasedCombat() && group.action != CoopGroupAction::Stealth && group.action != CoopGroupAction::Reload &&
		(group.action != CoopGroupAction::Stance || group.mercs.size() != 1))
		return MakeCoopBookAnswer(CoopBookOutcome::NotNow);

	std::vector<CoopSquadRefusal> refused;
	std::vector<Member> members;
	for (const TacticalEntityId& id : group.mercs)
	{
		TacticalActor* const merc = OwnMerc(view, id);
		if (!merc) refused.push_back({id, CoopSquadReason::Unavailable});
		else if (!MayActNow(id)) refused.push_back({id, CoopSquadReason::NotNow});
		else
		{
			members.push_back({id, merc});
			Forget(id);
		}
	}

	std::size_t done = 0;
	bool sneak = false;
	const auto give = [&](const Member& member, const TacticalIntentPayload& payload) {
		const Reason reason = host->orderOneOfMany(view.player, member.id, payload);
		if (reason == Reason::None) ++done;
		else refused.push_back({member.id, ReasonFor(reason)});
	};
	switch (group.action)
	{
		case CoopGroupAction::Move:
			done = MoveGroup(view, group, members, refused);
			break;
		case CoopGroupAction::Look:
			for (const Member& member : members)
			{
				const INT16 direction = GetDirectionToGridNoFromGridNo(group.tile, member.merc->position().gridNo());
				if (direction < 0 || direction >= NUM_WORLD_DIRECTIONS || direction == member.merc->position().direction()) ++done;
				else give(member, FaceTacticalIntent{static_cast<std::uint8_t>(direction)});
			}
			break;
		case CoopGroupAction::Stance:
		{
			static constexpr TacticalIntentStance Stances[] = {TacticalIntentStance::Standing, TacticalIntentStance::Crouched,
				TacticalIntentStance::Prone};
			static constexpr UINT8 Heights[] = {ANIM_STAND, ANIM_CROUCH, ANIM_PRONE};
			for (const Member& member : members)
			{
				const std::uint16_t state = member.merc->animationPlayback().state();
				if (state < NUMANIMATIONSTATES && gAnimControl[state].ubEndHeight == Heights[group.mode]) ++done;
				else give(member, StanceTacticalIntent{Stances[group.mode]});
			}
			break;
		}
		case CoopGroupAction::Stealth:
			sneak = std::none_of(members.begin(), members.end(),
				[](const Member& member) { return member.merc->movement().stealthMode() != FALSE; });
			for (const Member& member : members)
			{
				const bool now = member.merc->movement().stealthMode() != FALSE;
				// Stock leaves the robot and vehicles out of it.
				if ((member.merc->status().flags() & (SOLDIER_ROBOT | SOLDIER_VEHICLE)) ||
					(group.mode == CoopGroupMode::Alike && now == sneak)) continue;
				give(member, ToggleStealthTacticalIntent{now});
			}
			break;
		case CoopGroupAction::Stop:
			for (const Member& member : members) give(member, StopTacticalIntent{});
			break;
		case CoopGroupAction::Reload:
			if (!IsJa2TacticalTurnBasedCombat())
			{
				// Out of turns stock loads every gun they carry, without points; in a sector
				// without enemies also from what lies around, and the magazines with it.
				std::vector<TacticalActor*> loaders;
				for (const Member& member : members)
					if (!(member.merc->status().flags() & (SOLDIER_ROBOT | SOLDIER_VEHICLE))) loaders.push_back(member.merc);
				ReloadWeaponsLikeReloadAll(loaders.data(), loaders.size());
				done = members.size();
				break;
			}
			for (const Member& member : members) give(member, ReloadTacticalIntent{});
			// A full gun is no news as long as somebody loads theirs, as in stock.
			for (CoopSquadRefusal& row : refused)
				if (row.reason == CoopSquadReason::NotPossible) row.reason = CoopSquadReason::NothingToLoad;
			if (done)
				refused.erase(std::remove_if(refused.begin(), refused.end(),
					[](const CoopSquadRefusal& row) { return row.reason == CoopSquadReason::NothingToLoad; }), refused.end());
			break;
	}
	const auto outcome = done || refused.empty() ? CoopBookOutcome::Applied : CoopBookOutcome::Refused;
	Remember(view.player, group.action, std::move(refused));
	return MakeCoopBookAnswer(outcome, nullptr, sneak ? 1u : 0u);
}

// Stock's X over somebody beside the merc (Turn Based Input.cpp).
CoopBookAnswer RunDedicatedCoopExchange(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopExchangeOrder exchange;
	if (!ReadCoopExchangeOrder(order.bytes, exchange)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!PlayersMayAct(view)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	TacticalActor* const merc = OwnMerc(view, exchange.merc);
	TacticalActor* const other = ResolveJa2TacticalEntity(exchange.other);
	if (!merc || !other || !other->roster().active() || !other->roster().inSector() || other->vitals().health() < OKLIFE)
		return Refuse(CoopSquadReason::Unavailable);
	if (!MayActNow(exchange.merc)) return Refuse(CoopSquadReason::NotNow);
	if (!other->aiBehavior().neutral() && other->roster().side() != gbPlayerNum) return Refuse(CoopSquadReason::NotPossible);
	// In turns both pay for it, and only their own player spends a merc's points.
	if (IsJa2TacticalTurnBasedCombat() && other->roster().team() == gbPlayerNum && !view.controls(exchange.other))
		return Refuse(CoopSquadReason::Theirs);
	// Stock changes nobody who walks, and says nothing about it.
	if (Moves(*other) || (Moves(*merc) && !IsJa2TacticalCombatActive())) return Refuse(CoopSquadReason::NotNow);
	if (merc->position().level() != other->position().level() ||
		!CanSoldierReachGridNoInGivenTileLimit(merc, other->position().gridNo(), 1, merc->position().level()))
		return Refuse(CoopSquadReason::NoPath);
	const INT16 cost = APBPConstants[AP_EXCHANGE_PLACES];
	if (!EnoughPoints(merc, cost, 0, FALSE) || !EnoughPoints(other, cost, 0, FALSE)) return Refuse(CoopSquadReason::TooFewPoints);
	if (!CanExchangePlaces(merc, other, FALSE)) return Refuse(CoopSquadReason::NotPossible);
	return TryDispatchExchangePositionsCommandNow(exchange.merc, exchange.other, merc->position().gridNo(),
		other->position().gridNo(), merc->position().level(), SimulationCommandSource::NetworkPeer)
		? MakeCoopBookAnswer(CoopBookOutcome::Applied) : Refuse(CoopSquadReason::NotPossible);
}

CoopBookAnswer AskDedicatedCoopMilitia(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopExchangeOrder ask;
	if (!ReadCoopExchangeOrder(order.bytes, ask)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!PlayersMayAct(view)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	TacticalActor* merc = nullptr;
	TacticalActor* militia = nullptr;
	std::uint32_t may = 0;
	const CoopSquadReason reason = MilitiaHears(view, ask.merc, ask.other, merc, militia, may);
	if (reason == CoopSquadReason::TooFar && !IsJa2TacticalTurnBasedCombat())
	{
		UINT8 direction = 0;
		const INT32 beside = FindAdjacentGridEx(merc, militia->position().gridNo(), &direction, NULL, FALSE, TRUE);
		if (TileIsOutOfBounds(beside) || host->orderOneOfMany(view.player, ask.merc,
			MoveTacticalIntent{beside, WayOfWalking(*merc, false), false, false}) != Reason::None)
			return Refuse(CoopSquadReason::NoPath);
	}
	if (reason != CoopSquadReason::None) return Refuse(reason);
	if (!IsJa2TacticalTurnBasedCombat())
	{
		// Stock turns the two towards each other as they begin to talk.
		const INT16 direction = GetDirectionToGridNoFromGridNo(militia->position().gridNo(), merc->position().gridNo());
		if (direction >= 0 && direction < NUM_WORLD_DIRECTIONS)
		{
			SendSoldierSetDesiredDirectionEvent(merc, direction);
			SendSoldierSetDesiredDirectionEvent(militia, gOppositeDirection[direction]);
			(void)TacticalActorRouteExecution::stopAt(*merc, merc->position().gridNo(), merc->position().direction());
		}
	}
	return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, may);
}

// A line of stock's militia menu, carried out by the menu's own function.
CoopBookAnswer RunDedicatedCoopMilitia(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopMilitiaOrder militiaOrder;
	if (!ReadCoopMilitiaOrder(order.bytes, militiaOrder) || militiaOrder.line == CoopMilitiaLine::Cancel ||
		(militiaOrder.line == CoopMilitiaLine::MoveTo && TileIsOutOfBounds(militiaOrder.tile)))
		return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!PlayersMayAct(view)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	TacticalActor* merc = nullptr;
	TacticalActor* militia = nullptr;
	std::uint32_t may = 0;
	if (const CoopSquadReason reason = MilitiaHears(view, militiaOrder.merc, militiaOrder.militia, merc, militia, may);
		reason != CoopSquadReason::None) return Refuse(reason);
	if (!CoopMilitiaLineAllowed(militiaOrder.line, may)) return Refuse(CoopSquadReason::NoAnswer);

	SelectedMerc selected(*merc);
	if (!CaptureMilitiaControlTarget(militiaOrder.militia)) return Refuse(CoopSquadReason::Unavailable);
	MOUSE_REGION line{};
	MSYS_SetRegionUserData(&line, 0, static_cast<INT32>(militiaOrder.line));
	MilitiaControlMenuBtnCallBack(&line, MSYS_CALLBACK_REASON_LBUTTON_UP);
	if (militiaOrder.line != CoopMilitiaLine::MoveTo) return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	// Stock waits for the click on the tile here; the player has made it already.
	gsInterfaceLevel = militiaOrder.level;
	UINT32 event = 0;
	HandleRadioCursorClick(militiaOrder.tile, &event);
	return militia->aiPlanning().nextAction() == AI_ACTION_SEEK_OPPONENT ||
		militia->aiPlanning().nextAction() == AI_ACTION_MOVE_TO_CLIMB
		? MakeCoopBookAnswer(CoopBookOutcome::Applied) : Refuse(CoopSquadReason::NoPath);
}

CoopBookAnswer RunDedicatedCoopTurnMode(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopTurnModeOrder mode{};
	if (!ReadCoopTurnModeOrder(order.bytes, mode)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!PlayersMayAct(view)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	switch (mode)
	{
		case CoopTurnModeOrder::Start:
			if (!IsJa2TacticalCombatActive() && NumEnemyInSector() != 0) EnterCombatMode(OUR_TEAM);
			if (!IsJa2TacticalCombatActive()) return Refuse(CoopSquadReason::NotPossible);
			break;
		// Stock's lines about these three reach both players with the message history.
		case CoopTurnModeOrder::StartSneaking:
			HandleTBEnterTurnbased();
			// Stock says nothing at all while sneaking is off, or with its lines switched off.
			if (!IsJa2TacticalCombatActive() &&
				(!gGameSettings.fOptions[TOPTION_ALLOW_REAL_TIME_SNEAK] || gGameExternalOptions.fQuietRealTimeSneak))
				return Refuse(CoopSquadReason::NotPossible);
			break;
		case CoopTurnModeOrder::ToggleSneak:
			HandleTBToggleSneak();
			break;
		case CoopTurnModeOrder::ToggleForced:
			ToggleTurnMode();
			break;
	}
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer RunDedicatedCoopPlayerPause(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopPauseOrder pause;
	if (!ReadCoopPauseOrder(order.bytes, pause)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!pause.pause)
	{
		// A second key for a pause that is over already changes nothing.
		if (DedicatedCoopPlayerPause().serial() == pause.serial) EndDedicatedCoopPlayerPause("a player goes on");
		return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	}
	// Stock does not pause a talk; a box that both players share holds the game anyway.
	if (!view.tactical || gfInTalkPanel || (gTacticalStatus.uiFlags & ENGAGED_IN_CONV) || DedicatedCoopSurrenderPending() ||
		DedicatedCoopBattleNoticePending() || DedicatedCoopMeanwhilePending() || DedicatedCoopNpcQuestionPending())
		return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	(void)BeginDedicatedCoopPlayerPause(view.player, PlayerName(view));
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

// Stock's Ctrl+D: the turn ends, and nobody of the squad interrupts until the next one.
CoopBookAnswer RunDedicatedCoopEndTurnQuietly(const CoopBookView& view, const CoopBookOrder& order)
{
	if (!order.bytes.empty()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!PlayersMayAct(view) || !IsJa2TacticalTurnBasedCombat() || view.mercs.empty())
		return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	SetJa2PlayerInterruptsDisabled(true);
	if (host->orderOneOfMany(view.player, view.mercs.front(), EndTurnTacticalIntent{}) == Reason::None)
		return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	SetJa2PlayerInterruptsDisabled(false);
	return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
}

void WriteDedicatedCoopSquadOrders(const CoopBookView& view, CoopBookPublisher& book)
{
	ServeWaiting(view);
	const auto& pause = DedicatedCoopPlayerPause();
	CoopPausePage shown;
	shown.serial = pause.serial();
	shown.paused = pause.on();
	if (shown.paused)
	{
		shown.mine = pause.by() == view.player;
		shown.name = pause.name();
	}
	CoopBookWriter page;
	WriteCoopPausePage(page, shown);
	(void)book.write(CoopBookChapter::SquadOrders, CoopSquadPage::Pause, page.bytes());

	const auto result = results.find(view.player);
	if (result == results.end()) return;
	page.clear();
	WriteCoopSquadResultPage(page, result->second);
	(void)book.write(CoopBookChapter::SquadOrders, CoopSquadPage::Result, page.bytes());
}
