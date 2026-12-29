#include "DedicatedCoopSectorExit.h"

#include "StrategicGroupHost.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalWorldAdapter.h"
#include "SoldierRepository.h"
#include "Soldier macros.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Assignments.h"
#include "Exit Grids.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "Map Screen Helicopter.h"
#include "Overhead.h"
#include "PreBattle Interface.h"
#include "Quests.h"
#include "Queen Command.h"
#include "Squads.h"
#include "strategic.h"
#include "strategicmap.h"
#include "Strategic Movement.h"
#include "Strategic Pathing.h"
#include "Strategic Town Loyalty.h"
#include "Vehicles.h"

extern UINT32 UndergroundTacticalTraversalTime(INT8 bExitDirection); // strategicmap.cpp
extern void HandlePotentialMoraleHitForSkimmingSectors(GROUP* pGroup); // strategicmap.cpp

namespace
{
using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookOutcome;
using CoopSession::CoopSectorExitFacts;
using CoopSession::CoopSectorExitOrder;
using CoopSession::CoopSectorExitRefusal;
using CoopSession::CoopSectorExitWay;

static_assert(NORTH_STRATEGIC_MOVE == static_cast<int>(CoopSectorExitWay::North) &&
	EAST_STRATEGIC_MOVE == static_cast<int>(CoopSectorExitWay::East) &&
	SOUTH_STRATEGIC_MOVE == static_cast<int>(CoopSectorExitWay::South) &&
	WEST_STRATEGIC_MOVE == static_cast<int>(CoopSectorExitWay::West), "the ways are stock's strategic moves");

// One OK at a time: whoever is on the way out is waited for.
bool somebodyLeaves = false;
bool leaveAccepted = false;
DedicatedCoopExitGridPlan acceptedLeave;

CoopBookAnswer Refuse(CoopSectorExitRefusal refusal, const std::wstring& escorted = {}, bool female = false)
{
	const bool later = refusal == CoopSectorExitRefusal::NotNow || refusal == CoopSectorExitRefusal::Leaving;
	return CoopSession::MakeCoopBookAnswer(later ? CoopBookOutcome::NotNow : CoopBookOutcome::Refused, escorted.c_str(),
		CoopSession::PackCoopSectorExitRefusal(refusal, female));
}

INT8 StockWay(CoopSectorExitWay way) noexcept
{
	return way == CoopSectorExitWay::Grid ? static_cast<INT8>(-1) : static_cast<INT8>(way);
}

CoopSectorExitRefusal RefusalFor(DedicatedCoopExitGridCode code) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	switch (code)
	{
		case Code::Planned: return CoopSectorExitRefusal::None;
		case Code::WorldUnavailable: return CoopSectorExitRefusal::NotNow;
		case Code::NotOnExitGrid:
		case Code::NotAtEdge: return CoopSectorExitRefusal::TooFar;
		case Code::InvalidDestination:
		case Code::ImpassableEdge: return CoopSectorExitRefusal::Impassable;
		case Code::NoFreeSquad: return CoopSectorExitRefusal::NoSquad;
		case Code::MilitiaFightOn: return CoopSectorExitRefusal::MilitiaFight;
		default: return CoopSectorExitRefusal::Unavailable;
	}
}

// The order as it can still be meant: this world, and a merc of this player's.
bool Current(const CoopSession::CoopBookView& view, const CoopSectorExitOrder& wish) noexcept
{
	return view.tactical && wish.world == view.worldGeneration && view.controls(wish.merc);
}
}

CoopSectorExitRefusal CaptureDedicatedCoopSectorExit(const CoopSectorExitOrder& wish, bool battle,
	CoopSectorExitFacts& facts, std::wstring& escorted)
{
	using Refusal = CoopSectorExitRefusal;
	escorted.clear();
	facts = {};
	const TacticalActor* const merc = ResolveJa2TacticalEntity(wish.merc);
	if (!merc || !IsJa2TacticalWorldLoaded() || !merc->roster().inSector()) return Refusal::Unavailable;
	const bool grid = wish.way == CoopSectorExitWay::Grid;
	const bool rides = merc->assignment().current() == VEHICLE;
	// Everybody aboard leaves with a vehicle on the road; it takes no stairs.
	const TacticalActor* const vehicle = rides && VehicleIdIsValid(merc->deployment().vehicleId()) &&
		merc->deployment().vehicleId() != iHelicopterVehicleId ? GetSoldierStructureForVehicle(merc->deployment().vehicleId()) : nullptr;
	if ((merc->status().flags() & SOLDIER_VEHICLE) || (rides ? grid || !vehicle || !vehicle->roster().inSector() :
		(merc->status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) != 0)) return Refusal::Vehicle;
	if (!OK_CONTROLLABLE_MERC(merc)) return Refusal::Unavailable;
	const bool turns = IsJa2TacticalTurnBasedCombat();
	if (battle ? turns && (GetJa2TacticalCurrentTeam() != gbPlayerNum || CaptureJa2TacticalInterruptState().pending != 0)
		: IsJa2TacticalCombatActive()) return Refusal::NotNow;
	const INT8 way = StockWay(wish.way);
	const INT32 tile = grid ? wish.tile : 0;
	GROUP* const group = GetGroup(merc->deployment().groupId());
	if (!group || group->fBetweenSectors) return Refusal::Unavailable;
	CoopSectorExitFacts now;
	// A refusal names the merc as "he" or "she" as well.
	now.female = facts.female = merc->identity().profile() != NO_PROFILE && gMercProfiles[merc->identity().profile()].bSex != MALE;
	if (grid)
	{
		EXITGRID exit;
		if (TileIsOutOfBounds(tile) || !GetExitGrid(static_cast<UINT32>(tile), &exit)) return Refusal::Impassable;
		now.instant = true;
	}
	else
	{
		const INT32 minutes = gbWorldSectorZ > 0
			? (UndergroundTacticalTraversalTime(way) == 0 ? 0 : -1)
			: GetSectorMvtTimeForGroupWithoutUiCache(static_cast<UINT8>(SECTOR(gWorldSectorX, gWorldSectorY)), way, group);
		if (minutes < 0 || (minutes == 0 && gbWorldSectorZ <= 0)) return Refusal::Impassable;
		// A vehicle takes the road over the map, however short it is (PlanDedicatedCoopSectorLeave).
		now.instant = minutes <= 5 && !rides;
	}
	now.vehicle = rides;
	const INT8 squad = merc->assignment().current();
	UINT32 minutes = 0;
	gfRobotWithoutControllerAttemptingTraversal = FALSE;
	// Stock counts the riders by the squad their vehicle is in.
	const BOOLEAN stock = OKForSectorExitOf(merc->identity().id(), rides ? vehicle->assignment().current() : squad, way, tile, &minutes);
	const bool invalid = gfInvalidTraversal != FALSE, robot = gfRobotWithoutControllerAttemptingTraversal != FALSE;
	const bool lone = gfLoneEPCAttemptingTraversal != FALSE;
	const unsigned isolated = gubLoneMercAttemptingToAbandonEPCs;
	const SoldierID left = gbPotentiallyAbandonedEPCSlotID;
	// Stock takes them back once it has said why (HandleCheckForExitArrowsInput).
	gfInvalidTraversal = gfRobotWithoutControllerAttemptingTraversal = gfLoneEPCAttemptingTraversal = FALSE;
	gubLoneMercAttemptingToAbandonEPCs = 0;
	auto& soldiers = GetJa2SoldierRepository();
	if (!stock)
	{
		if (invalid) return Refusal::Impassable;
		if (robot) return Refusal::Robot;
		if (lone) return Refusal::Escorted;
		if (isolated)
		{
			const TacticalActor* const other = left < NOBODY ? soldiers.resolve(left) : nullptr;
			if (other) escorted = other->identity().name();
			return isolated == 1 ? Refusal::Isolates : Refusal::IsolatesMany;
		}
		return Refusal::TooFar;
	}
	if (grid && turns && !gGameExternalOptions.fGridExitInTurnBased) return Refusal::TurnMode;
	now.squad = stock == 2;
	now.robot = robot;
	now.company = NumberOfPlayerControllableMercsInSquad(squad) > 1;
	now.escorted = AM_AN_EPC(merc) != 0;
	now.enemies = battle || gTacticalStatus.fEnemyInSector;
	now.militia = gbWorldSectorZ <= 0 && NumNonPlayerTeamMembersInSector(gWorldSectorX, gWorldSectorY, MILITIA_TEAM) != 0;
	now.alone = true;
	unsigned present = 0, escorts = 0;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		const TacticalActor* const other = soldiers.resolve(id);
		if (!other || !other->roster().active()) continue;
		if (OK_INSECTOR_MERC(other)) ++present;
		if (other == merc) continue;
		const INT8 assignment = other->assignment().current();
		const bool together = assignment == squad && (!rides || other->deployment().vehicleId() == merc->deployment().vehicleId());
		// Conscious mercs of another squad or vehicle here (InternalInitSectorExitMenu).
		if (!other->deployment().isBetweenSectors() && other->deployment().sectorX() == gWorldSectorX &&
			other->deployment().sectorY() == gWorldSectorY && other->deployment().sectorZ() == gbWorldSectorZ &&
			other->vitals().health() >= OKLIFE && !together && assignment != ASSIGNMENT_POW && assignment != IN_TRANSIT &&
			assignment != ASSIGNMENT_DEAD && assignment != ASSIGNMENT_MINIEVENT && assignment != ASSIGNMENT_REBELCOMMAND &&
			!(other->status().flags() & SOLDIER_VEHICLE)) now.others = true;
		if (!together) continue;
		if (!AM_AN_EPC(other)) now.alone = false;
		else
		{
			++escorts;
			escorted = other->identity().name();
		}
	}
	now.combat = IsJa2TacticalCombatActive() && present != 1;
	if (now.escorted) now.alone = false;
	now.escorts = static_cast<std::uint8_t>(escorts > 2 ? 2 : escorts);
	facts = now;
	return Refusal::None;
}

CoopBookAnswer AskDedicatedCoopSectorExit(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	CoopSectorExitOrder wish;
	if (!CoopSession::ReadCoopSectorExitOrder(order.bytes, false, wish)) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!Current(view, wish)) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Stale);
	if (DedicatedCoopSectorExitBusy()) return Refuse(CoopSectorExitRefusal::Leaving);
	CoopSectorExitFacts facts;
	std::wstring escorted;
	const CoopSectorExitRefusal refusal = CaptureDedicatedCoopSectorExit(wish, !view.securedSector, facts, escorted);
	if (refusal != CoopSectorExitRefusal::None) return Refuse(refusal, escorted, facts.female);
	return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Applied, escorted.c_str(), CoopSession::PackCoopSectorExitFacts(facts));
}

CoopBookAnswer LeaveDedicatedCoopSector(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	CoopSectorExitOrder wish;
	if (!CoopSession::ReadCoopSectorExitOrder(order.bytes, true, wish)) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!Current(view, wish)) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Stale);
	if (DedicatedCoopSectorExitBusy()) return Refuse(CoopSectorExitRefusal::Leaving);
	const bool battle = !view.securedSector;
	CoopSectorExitFacts facts;
	std::wstring escorted;
	const CoopSectorExitRefusal refusal = CaptureDedicatedCoopSectorExit(wish, battle, facts, escorted);
	if (refusal != CoopSectorExitRefusal::None) return Refuse(refusal, escorted, facts.female);
	// Somebody walked away, fell or came since the menu opened.
	if (!CoopSession::CoopSectorExitMenu::offers(facts, wish.whole)) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Stale);
	DedicatedCoopSectorLeave leave;
	leave.merc = wish.merc; leave.way = StockWay(wish.way); leave.whole = wish.whole; leave.battle = battle;
	leave.load = wish.load && facts.instant;
	DedicatedCoopExitGridPlan plan;
	const DedicatedCoopExitGridCode code = PlanDedicatedCoopSectorLeave(leave, plan);
	if (code != DedicatedCoopExitGridCode::Planned) return Refuse(RefusalFor(code));
	acceptedLeave = plan;
	leaveAccepted = true;
	return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, plan.keepWorld ? 1u : 0u);
}

void SetDedicatedCoopSectorExitBusy(bool busy) noexcept
{
	somebodyLeaves = busy;
}

bool DedicatedCoopSectorExitBusy() noexcept { return somebodyLeaves || leaveAccepted; }

bool TakeDedicatedCoopSectorLeave(DedicatedCoopExitGridPlan& plan) noexcept
{
	if (!leaveAccepted) return false;
	leaveAccepted = false;
	plan = acceptedLeave;
	return true;
}

StrategicGroupId DedicatedCoopTravellersGroup(const DedicatedCoopExitGridPlan& plan) noexcept
{
	try
	{
		const TacticalActor* const first = plan.memberCount ? ResolveJa2TacticalEntity(plan.members[0]) : nullptr;
		return first ? GetJa2StrategicGroupId(first->deployment().groupId()) : StrategicGroupId{};
	}
	catch (...)
	{
		return {};
	}
}

bool SeparateDedicatedCoopTravellers(DedicatedCoopExitGridPlan& plan) noexcept
{
	if (!plan.menu) return true;
	try
	{
		std::size_t empty = 0;
		for (INT8 squad = 0; squad < NUMBER_OF_SQUADS; ++squad) empty += SquadIsEmpty(squad) ? 1u : 0u;
		if (empty < plan.downCount + (plan.alone ? 1u : 0u)) return false;
		TacticalActor* const merc = plan.alone && plan.memberCount == 1 ? ResolveJa2TacticalEntity(plan.members[0]) : nullptr;
		if (plan.alone && !merc) return false;
		for (std::size_t i = 0; i < plan.downCount; ++i)
			if (TacticalActor* const fallen = ResolveJa2TacticalEntity(plan.down[i])) (void)AddCharacterToUniqueSquad(fallen);
		plan.downCount = 0;
		if (!merc) return true;
		// JumpIntoAdjacentSector's own notes on who left which squad.
		const INT8 squad = merc->assignment().current();
		const UINT8 before = merc->deployment().groupId();
		if (AddCharacterToUniqueSquad(merc) < 0) return false;
		if (!merc->assignment().mergeTraversalAllowance() && squad >= 0 && squad < ON_DUTY)
		{
			merc->assignment().desiredSquad() = squad;
			merc->assignment().mergeTraversalAllowance() = 2;
			GROUP* const stays = GetGroup(before);
			for (PLAYERGROUP* entry = stays ? stays->pPlayerList : nullptr; entry; entry = entry->next)
				if (TacticalActor* const member = ResolvePlayerGroupMember(entry); member && member != merc)
				{
					member->assignment().mergeTraversalAllowance() = 100;
					member->assignment().desiredSquad() = NO_ASSIGNMENT;
				}
		}
		plan.alone = false;
		plan.group = DedicatedCoopTravellersGroup(plan);
		return plan.group.valid();
	}
	catch (...)
	{
		return false;
	}
}

DedicatedCoopExitGridCode ApplyDedicatedCoopSectorLeave(const DedicatedCoopExitGridPlan& plan) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	try
	{
		// Everybody leaving a sector without enemies goes the shared way over the map.
		if (!plan.menu || (!plan.retreat && !plan.keepWorld)) return Code::Changed;
		DedicatedCoopExitGridPlan going;
		const Code planned = ReplanDedicatedCoopTraversal(plan, going);
		if (planned != Code::Planned) return planned;
		if (!SameDedicatedCoopExitGridPlan(going, plan)) return Code::Changed;
		if (!SeparateDedicatedCoopTravellers(going)) return Code::NoFreeSquad;
		GROUP* const group = ResolveJa2StrategicGroup(going.group);
		if (!group) return Code::GroupUnavailable;
		if (NumEnemiesInAnySector(gWorldSectorX, gWorldSectorY, gbWorldSectorZ))
		{
			// The last of the players' mercs to leave enemies behind pays for it.
			if (going.memberCount >= PlayerMercsInSector(plan.originX, plan.originY, plan.originZ))
			{
				HandleLoyaltyImplicationsOfMercRetreat(RETREAT_TACTICAL_TRAVERSAL, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
				HandlePOWQuestState(Q_END, QUEST_INTERROGATION, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
			}
			if (plan.edge == NoDedicatedCoopEdge) HandlePotentialMoraleHitForSkimmingSectors(group);
			for (std::size_t i = 0; i < going.memberCount; ++i)
			{
				const TacticalActor* const merc = ResolveJa2TacticalEntity(going.members[i]);
				if (merc && merc->identity().profile() != NO_PROFILE)
					++gMercProfiles[merc->identity().profile()].records.usBattlesRetreated;
			}
		}
		if (going.edgeTravel)
		{
			// Stock's walk to the next sector, for those who do not come back with us
			// (AllMercsHaveWalkedOffSector): between the sectors until they arrive.
			ClearMercPathsAndWaypointsForAllInGroup(group);
			group->ubPrevX = plan.x;
			group->ubPrevY = plan.y;
			RetreatGroupToPreviousSector(group);
			TakeDedicatedCoopVehicleOffTheField(*group);
			// Out of a quiet sector it is a walk, no flight.
			if (!plan.retreat) group->uiFlags &= ~GROUPFLAG_JUST_RETREATED_FROM_BATTLE;
			return Code::Planned;
		}
		// AllMercsWalkedToExitGrid without loading the new sector.
		for (std::size_t i = 0; i < going.memberCount; ++i)
		{
			TacticalActor* const merc = ResolveJa2TacticalEntity(going.members[i]);
			if (!merc) return Code::GroupUnavailable;
			if (plan.edge != NoDedicatedCoopEdge)
			{
				(void)SetInsertionDataFromAdjacentMoveDirection(merc, plan.edge, 0);
				merc->deployment().useExitGridForReentryDirection() = FALSE;
			}
			else
			{
				merc->deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;
				merc->deployment().strategicInsertionData() = plan.destinationGrid;
				merc->deployment().useExitGridForReentryDirection() = TRUE;
			}
			RemoveSoldierFromTacticalSector(merc, TRUE);
		}
		// Stock's autoresolve would fight on for militia who only lie there.
		if (!plan.keepWorld) (void)KillIncapacitatedMilitiaInSector();
		// The sector they left is put away by the frame loop, not by stock's look whether
		// anybody is still here.
		const BOOLEAN traversal = gfTacticalTraversal;
		gfTacticalTraversal = TRUE;
		SetGroupSectorValue(plan.x, plan.y, plan.z, group->ubGroupID);
		gfTacticalTraversal = traversal;
		(void)AttemptToMergeSeparatedGroups(group, FALSE);
		return Code::Planned;
	}
	catch (...)
	{
		gfTacticalTraversal = FALSE;
		return Code::WorldUnavailable;
	}
}
