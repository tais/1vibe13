#include "DedicatedCoopWorldUse.h"

#include "DedicatedCoopPlayerPause.h"
#include "DedicatedCoopTacticalHost.h"
#include "GameContext.h"

#include "Animation Control.h"
#include "Assignments.h"
#include "Dialogue Control.h"
#include "DisplayCover.h"
#include "Disease.h"
#include "Food.h"
#include "GameSettings.h"
#include "HandItemUse.h"
#include "Handle Items.h"
#include "Handle UI.h"
#include "Interface.h"
#include "Isometric Utils.h"
#include "LOS.h"
#include "Militia Control.h"
#include "Item Types.h"
#include "Items.h"
#include "NPC.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "Simulation Commands.h"
#include "Soldier Find.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Soldier macros.h"
#include "Structure Wrap.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorBattleSounds.h"
#include "TacticalActorConditions.h"
#include "TacticalActorCovertOps.h"
#include "TacticalActorDisease.h"
#include "TacticalActorDragging.h"
#include "TacticalActorEquipment.h"
#include "TacticalActorFieldOperations.h"
#include "TacticalActorInteractions.h"
#include "TacticalActorMedicalSession.h"
#include "TacticalActorModifiers.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorRangedActions.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "World Items.h"
#include "ai.h"
#include "opplist.h"
#include "soldier profile type.h"
#include "worlddef.h"
#include "worldman.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

using namespace CoopSession;

static_assert(INTERACTIVE_STRUCTURE_HACKABLE == 1 && INTERACTIVE_STRUCTURE_TYPE_MAX == CoopUseActions + 1,
	"the places must keep stock's numbers");

namespace
{
using Clock = std::chrono::steady_clock;

constexpr UINT32 CovertClothes = SOLDIER_COVERT_CIV | SOLDIER_COVERT_SOLDIER;

// ---- who may do what ----

TacticalActor* InSector(const TacticalEntityId& id) noexcept
{
	TacticalActor* const actor = ResolveJa2TacticalEntity(id);
	return actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() > 0 &&
		!TileIsOutOfBounds(actor->position().gridNo()) ? actor : nullptr;
}

CoopBookAnswer Refused(CoopUseReason why) { return MakeCoopBookAnswer(CoopBookOutcome::Refused, nullptr, static_cast<std::uint32_t>(why)); }
CoopBookAnswer Applied(std::uint32_t detail = 0) { return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, detail); }

// One of this player's mercs who takes an order now; else what the player hears. The
// moment and the merc are the ones every other tactical order asks for
// (DedicatedCoopTacticalHost): their turn, nothing under way (somebody who walks up to
// strike counts), no question open to both players, a game that runs, and nobody who is
// on an assignment.
TacticalActor* Ready(const CoopBookView& view, const TacticalEntityId& id, CoopBookAnswer& answer)
{
	const DedicatedCoopTacticalJa2LiveState live(GetGameContext());
	DedicatedCoopTacticalTurnState turn;
	if (!view.tactical || DedicatedCoopPlayersPaused() || !live.captureTurn(turn) || !turn.worldLoaded ||
		turn.sharedDecisionPending || turn.pendingCombatActions != 0 || turn.interruptPending ||
		(turn.turnBased && turn.inCombat && turn.currentTeam != turn.playerTeam))
	{
		answer = MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		return nullptr;
	}
	TacticalActor* const merc = view.controls(id) ? InSector(id) : nullptr;
	DedicatedCoopTacticalActorState state;
	if (!merc || merc->vitals().health() < OKLIFE || merc->collapseState().tactical() || merc->inventory().size() <= HANDPOS ||
		merc->animationPlayback().state() >= NUMANIMATIONSTATES || !live.captureActor(id, state) || !state.exactIdentity ||
		!state.controllable)
	{
		answer = Refused(CoopUseReason::Unavailable);
		return nullptr;
	}
	if (turn.interruptPhase == TacticalInterruptPhase::Active && !state.interruptActionEligible)
	{
		answer = MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		return nullptr;
	}
	return merc;
}

// As every other order wakes whoever sleeps (DedicatedCoopTacticalJa2LiveState::wakeForOrder).
void Wake(TacticalActor& merc)
{
	if (!merc.assignment().isAsleep()) return;
	const UINT16 animation = merc.animationPlayback().state();
	if (animation == SLEEPING || animation == GOTO_SLEEP)
		TacticalActorAnimationTransitions::changeState(merc, STANDING, 1, TRUE);
	WakeMercForOrders(merc);
}

// Stock's functions about the selected merc and the level in view, for one who is not
// selected on the server.
class SelectedMerc
{
public:
	explicit SelectedMerc(TacticalActor& merc) noexcept : before_(gusSelectedSoldier), level_(gsInterfaceLevel),
		event_(guiPendingOverrideEvent)
	{
		gusSelectedSoldier = merc.identity().id();
		gsInterfaceLevel = merc.position().level();
	}
	~SelectedMerc()
	{
		gusSelectedSoldier = before_;
		gsInterfaceLevel = level_;
		guiPendingOverrideEvent = event_;
	}
	SelectedMerc(const SelectedMerc&) = delete;
	SelectedMerc& operator=(const SelectedMerc&) = delete;
private:
	SoldierID before_;
	INT16 level_;
	UINT32 event_;
};

// Nobody hears about somebody the players cannot see.
bool InSight(const TacticalActor& actor) noexcept
{
	return actor.roster().team() == gbPlayerNum || actor.awareness().visibility() != -1;
}

template <class Run>
CoopBookAnswer Guarded(Run&& run)
{
	try { return run(); }
	catch (...) { return MakeCoopBookAnswer(CoopBookOutcome::NotNow); }
}

// ---- the way there ----

// Stock's walk to beside something, with what the merc does there (HandleItem): the points
// of the walk, 0 when the merc is there; negative: no way.
INT32 WalkPoints(TacticalActor& merc, INT32 from)
{
	if (TileIsOutOfBounds(from)) return -1;
	if (from == merc.position().gridNo()) return 0;
	const INT32 points = PlotPath(&merc, from, NO_COPYROUTE, NO_PLOT, TEMPORARY, static_cast<UINT16>(merc.movement().mode()),
		NOT_STEALTH, FORWARD, merc.actionPoints().current());
	return points > 0 ? points : -1;
}

void WalkUp(TacticalActor& merc, INT32 from, UINT8 action, INT32 target, INT32 more)
{
	merc.pendingAction().begin(action);
	merc.pendingAction().secondaryData() = target;
	merc.pendingAction().tertiaryData() = static_cast<INT8>(more);
	merc.pendingAction().resetAnimationCount();
	(void)TacticalActorRouteExecution::requestPath(merc, from, merc.movement().mode(),
		TacticalActorRouteExecution::PathOrigin::System, true);
}

bool Affords(TacticalActor& merc, INT32 points)
{
	return points <= (std::numeric_limits<INT16>::max)() && EnoughPoints(&merc, static_cast<INT16>(points), 0, FALSE);
}

// ---- computers, taps and machines ----

// Finding every place in a sector takes longer than one frame may.
struct Places
{
	std::uint64_t world = 0;
	std::vector<CoopUsePlace> found, shown;
	INT32 next = 0;
	Clock::time_point rest{};
};
Places places;

constexpr auto PlacesSlice = std::chrono::milliseconds(2);
constexpr auto PlacesRest = std::chrono::seconds(3);

UINT8 PlaceAt(INT32 tile, INT8 level)
{
	UINT16 structure = 0;
	const UINT16 action = TileIsOutOfBounds(tile) ? UINT16(0) : InteractiveActionPossibleAtGridNo(tile, static_cast<UINT8>(level), structure);
	return action <= CoopUseActions ? static_cast<UINT8>(action) : UINT8(0);
}

void LookForPlaces(std::uint64_t world)
{
	if (places.world != world)
	{
		places = {};
		places.world = world;
	}
	const auto now = Clock::now();
	if (!gMaxInteractiveStructureRead || now < places.rest) return;
	for (; places.next < WORLD_MAX; ++places.next)
	{
		if (places.next % 64 == 0 && Clock::now() - now > PlacesSlice) return;
		const UINT8 action = PlaceAt(places.next, 0);
		if (action && places.found.size() < MaximumCoopUsePlaces) places.found.push_back({places.next, action});
	}
	places.shown = std::move(places.found);
	places.found.clear();
	places.next = 0;
	places.rest = now + PlacesRest;
}

INT32 PlaceGrid(TacticalActor& merc, INT32 tile, INT32& beside)
{
	UINT8 direction = 0;
	beside = tile;
	return FindAdjacentGridEx(&merc, tile, &direction, &beside, TRUE, FALSE);
}

// ---- the questions ----

struct StealOffer
{
	CoopStealQuestion question;
	std::uint64_t world = 0;
	INT32 thiefTile = NOWHERE, victimTile = NOWHERE;
};
struct ParleyOffer
{
	CoopParleyQuestion question;
	std::uint64_t world = 0;
};
struct SurgeryConsent
{
	TacticalEntityId medic, patient;
};
std::vector<StealOffer> steals;
std::vector<ParleyOffer> parleys;
std::vector<SurgeryConsent> consents;
// Only ever rises: an answer never finds the question of another day.
std::uint32_t lastNumber = 0;

bool PlayersTurn() noexcept
{
	return !IsJa2TacticalTurnBasedCombat() || GetJa2TacticalCurrentTeam() == gbPlayerNum;
}

bool SameWorld(std::uint64_t world) noexcept
{
	return IsJa2TacticalWorldLoaded() && CaptureJa2TacticalWorld().worldGeneration == world;
}

// Stock holds the game while its list is open. Here the thief keeps hold of the victim only
// while both stay where they are.
bool Holds(const StealOffer& offer)
{
	if (!SameWorld(offer.world) || !PlayersTurn()) return false;
	const TacticalActor* const thief = InSector(offer.question.thief);
	const TacticalActor* const victim = InSector(offer.question.victim);
	return thief && victim && thief->vitals().health() >= OKLIFE && !thief->collapseState().tactical() &&
		thief->position().gridNo() == offer.thiefTile && victim->position().gridNo() == offer.victimTile &&
		thief->position().level() == victim->position().level();
}

// Over a radio stock talks at any distance (HandleTalkInit).
bool InEarshot(TacticalActor& merc, const TacticalActor& target)
{
	return merc.position().level() == target.position().level() && (RadioIsEquipped(&merc) ||
		PythSpacesAway(merc.position().gridNo(), target.position().gridNo()) <= NPC_TALK_RADIUS + 2);
}

bool Holds(const ParleyOffer& offer)
{
	if (!SameWorld(offer.world) || !PlayersTurn()) return false;
	TacticalActor* const merc = InSector(offer.question.merc);
	const TacticalActor* const target = InSector(offer.question.target);
	return merc && target && merc->vitals().health() >= OKLIFE && !merc->collapseState().tactical() &&
		target->vitals().health() >= OKLIFE && InSight(*target) && TacticalActorConditions::canBeCaptured(*target) &&
		InEarshot(*merc, *target) &&
		(offer.question.about == CoopParley::AbandonFight) == (gTacticalStatus.bBoxingState != NOT_BOXING);
}

void LetGo(const TacticalEntityId& thief) noexcept
{
	if (TacticalActor* const merc = ResolveJa2TacticalEntity(thief))
		merc->featureFlags().primaryFlags() &= ~SOLDIER_ACCESSTEAMMEMBER;
}

void DropOldQuestions()
{
	steals.erase(std::remove_if(steals.begin(), steals.end(), [](const StealOffer& offer) {
		if (Holds(offer)) return false;
		LetGo(offer.question.thief);
		return true;
	}), steals.end());
	parleys.erase(std::remove_if(parleys.begin(), parleys.end(), [](const ParleyOffer& offer) { return !Holds(offer); }),
		parleys.end());
	// Agreed to, but the medic went elsewhere on the way.
	consents.erase(std::remove_if(consents.begin(), consents.end(), [](const SurgeryConsent& consent) {
		const TacticalActor* const medic = IsJa2TacticalWorldLoaded() ? InSector(consent.medic) : nullptr;
		return !medic || !InSector(consent.patient) || medic->pendingAction().action() != MERC_GIVEAID;
	}), consents.end());
}

// ---- first aid ----

// Whether stock's click asks about a surgery first (UIHandleCAMercShoot).
bool SurgeryPossible(TacticalActor& medic, TacticalActor& patient)
{
	return ItemIsMedicalKit(medic.inventory()[HANDPOS].usItem) &&
		NUM_SKILL_TRAITS(&medic, DOCTOR_NT) >= gSkillTraitValues.ubDONumberTraitsNeededForSurgery &&
		(patient.roster().team() == OUR_TEAM || patient.roster().team() == MILITIA_TEAM) &&
		(IS_MERC_BODY_TYPE((&patient)) || IS_CIV_BODY_TYPE((&patient))) && gGameOptions.fNewTraitSystem &&
		patient.vitals().healableInjury() >= 100 && &patient != &medic;
}

std::uint32_t SurgeryQuestion(TacticalActor& medic, TacticalActor& patient)
{
	const INT32 injury = patient.vitals().healableInjury();
	const INT32 traits = gSkillTraitValues.ubDOSurgeryHealPercentOnTop * NUM_SKILL_TRAITS(&medic, DOCTOR_NT);
	const INT32 plain = injury * (gSkillTraitValues.ubDOSurgeryHealPercentBase + traits) / 10000;
	const bool bleeds = patient.vitals().bleeding() != 0;
	if (!bleeds && plain <= 0) return PackCoopSurgery(CoopSurgeryQuestion::TooSmall, false, 0, 0);
	INT32 blood = -1;
	if (gSkillTraitValues.ubDOSurgeryHealPercentBloodbag > 0 && TacticalActorEquipment::objectWithFlag(medic, BLOOD_BAG))
		blood = injury * (gSkillTraitValues.ubDOSurgeryHealPercentBase + gSkillTraitValues.ubDOSurgeryHealPercentBloodbag + traits) / 10000;
	return PackCoopSurgery(blood > plain ? CoopSurgeryQuestion::WithBlood : CoopSurgeryQuestion::YesNo, bleeds,
		static_cast<unsigned>((std::max)(plain, INT32(0))), static_cast<unsigned>((std::max)(blood, INT32(0))));
}

void ForgetConsent(const TacticalEntityId& medic)
{
	consents.erase(std::remove_if(consents.begin(), consents.end(),
		[&](const SurgeryConsent& consent) { return consent.medic == medic; }), consents.end());
}

INT32 AidGrid(TacticalActor& medic, const TacticalActor& patient, UINT8& direction, INT32& treated)
{
	treated = patient.position().gridNo();
	return FindAdjacentGridEx(&medic, patient.position().gridNo(), &direction, &treated, TRUE, FALSE);
}

// HandleItem's medkit: beside the patient at once, else on the way there first.
CoopBookAnswer BeginAid(TacticalActor& medic, TacticalActor& patient)
{
	UINT8 direction = 0;
	INT32 treated = NOWHERE;
	const INT32 from = AidGrid(medic, patient, direction, treated);
	const INT32 walk = WalkPoints(medic, from);
	if (walk < 0) return Refused(CoopUseReason::NoPath);
	if (Water(from, medic.position().level())) return Refused(CoopUseReason::CannotTreat);
	if (!Affords(medic, walk + TacticalActorMedicalSession::beginActionPointCost(medic))) return Refused(CoopUseReason::TooFewPoints);
	if (from != medic.position().gridNo())
	{
		WalkUp(medic, from, MERC_GIVEAID, patient.position().gridNo(), direction);
		return Applied();
	}
	// Who will not be treated says so.
	return TacticalActorMedicalSession::beginFirstAid(medic, treated, direction) ? Applied() : Refused(CoopUseReason::SaidIt);
}

CoopBookAnswer Aid(TacticalActor& medic, TacticalActor& patient, std::uint8_t choice)
{
	const bool surgery = SurgeryPossible(medic, patient);
	const TacticalEntityId medicId = GetJa2TacticalEntityId(medic), patientId = GetJa2TacticalEntityId(patient);
	switch (choice)
	{
		case CoopSurgeryAsk:
			if (surgery) return Applied(SurgeryQuestion(medic, patient));
			break;
		case CoopSurgeryWithBlood:
		case CoopSurgeryYes:
		{
			if (!surgery) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
			OBJECTTYPE* const blood = choice == CoopSurgeryWithBlood ? TacticalActorEquipment::objectWithFlag(medic, BLOOD_BAG) : nullptr;
			if (choice == CoopSurgeryWithBlood && !blood) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
			ForgetConsent(medicId);
			consents.push_back({medicId, patientId});
			// SurgeryRequesterCallback, but the bag is used up only once the medic can go.
			const bool infected = blood && ((*blood)[0]->data.sObjectFlag & INFECTED) && gGameExternalOptions.fDiseaseContaminatesItems;
			const CoopBookAnswer begun = BeginAid(medic, patient);
			if (begun.outcome != CoopBookOutcome::Applied)
			{
				ForgetConsent(medicId);
				return begun;
			}
			if (blood)
			{
				if (infected) TacticalActorDisease::infect(patient, 0);
				blood->RemoveObjectsFromStack(1);
				if (blood->ubNumberOfObjects <= 0) DeleteObj(blood);
				medic.featureFlags().secondaryFlags() |= SOLDIER_SURGERY_BOOSTED;
			}
			if (medic.pendingAction().action() != MERC_GIVEAID) ForgetConsent(medicId);
			return begun;
		}
		default:
			ForgetConsent(medicId);
			if (!patient.vitals().bleeding() && patient.vitals().health() >= OKLIFE) return Refused(CoopUseReason::NoNeed);
			return BeginAid(medic, patient);
	}
	bool asks = false;
	switch (TacticalFirstAidClickRefusal(medicId, patientId, asks))
	{
		case TacticalFirstAidRefusal::CannotTreat: return Refused(CoopUseReason::CannotTreat);
		case TacticalFirstAidRefusal::NoMedicalSkill: return Refused(CoopUseReason::NoMedicalSkill);
		case TacticalFirstAidRefusal::NeedsRest: return Refused(CoopUseReason::NeedsRest);
		case TacticalFirstAidRefusal::NoNeed: return Refused(CoopUseReason::NoNeed);
		default: break;
	}
	return BeginAid(medic, patient);
}

// ---- the empty hand ----

// Whom stock's hand cursor steals from (HandleHandCursorClick).
bool MayRob(TacticalActor& thief, const TacticalActor& victim)
{
	if (&thief == &victim || !InSight(victim) || victim.position().level() != thief.position().level()) return false;
	if (victim.roster().team() == gbPlayerNum)
		return AllowedToStealFromTeamMate(thief.identity().id(), victim.identity().id()) != FALSE;
	return !victim.aiBehavior().neutral() && victim.roster().side() != gbPlayerNum && victim.vitals().health() >= OKLIFE &&
		!victim.skillState().cooldown(SOLDIER_COOLDOWN_CRYO);
}

INT32 StealPoints(TacticalActor& thief, TacticalActor& victim, INT32& from)
{
	UINT8 direction = 0;
	INT32 beside = victim.position().gridNo();
	from = FindAdjacentGridEx(&thief, victim.position().gridNo(), &direction, &beside, TRUE, FALSE);
	return from == -1 ? -1 : GetAPsToStealItem(&thief, &victim, from);
}

INT32 SearchPoints(TacticalActor& merc, INT32 tile, INT32& from)
{
	from = AdjustGridNoForItemPlacement(&merc, tile);
	const INT32 walk = WalkPoints(merc, from);
	return walk < 0 ? -1 : walk + GetBasicAPsToPickupItem(&merc);
}

// ---- the jump ----

bool MayJump(TacticalActor& merc, INT32 tile, bool held)
{
	if (TileIsOutOfBounds(tile) || tile == merc.position().gridNo()) return false;
	// Over somebody who lies there only where there is no way around.
	return MayJumpTo(&merc, tile, merc.position().level(), held || WalkPoints(merc, tile) < 0, held) != FALSE;
}

// Whose mercs "Improve gear" is for, as long as stock's function runs.
const CoopBookView* gearView = nullptr;
struct GearOf
{
	explicit GearOf(const CoopBookView& view) noexcept { gearView = &view; }
	~GearOf() { gearView = nullptr; }
	GearOf(const GearOf&) = delete;
	GearOf& operator=(const GearOf&) = delete;
};
BOOLEAN IsTheirMerc(const TacticalActor& merc) { return gearView && gearView->controls(GetJa2TacticalEntityId(merc)); }
}

// ---- stock's functions that would open a box ----

void OfferDedicatedCoopStolenItems(TacticalActor& thief, TacticalActor& victim, const ITEM_POOL* pockets) noexcept
{
	try
	{
		StealOffer offer;
		offer.question.thief = GetJa2TacticalEntityId(thief);
		offer.question.victim = GetJa2TacticalEntityId(victim);
		offer.world = CaptureJa2TacticalWorld().worldGeneration;
		offer.thiefTile = thief.position().gridNo();
		offer.victimTile = victim.position().gridNo();
		for (const ITEM_POOL* row = pockets; row && offer.question.items.size() < MaximumCoopStolenItems; row = row->pNext)
		{
			if (row->iItemIndex < 0 || static_cast<std::size_t>(row->iItemIndex) >= victim.inventory().size() ||
				row->iItemIndex > 255) continue;
			const OBJECTTYPE& carried = victim.inventory()[static_cast<std::size_t>(row->iItemIndex)];
			if (!carried.exists() || carried.objectStack.empty()) continue;
			offer.question.items.push_back({static_cast<std::uint8_t>(row->iItemIndex), carried.usItem, carried.ubNumberOfObjects,
				static_cast<std::uint8_t>((std::max)(0, (std::min)(int(carried[0]->data.objectStatus), 100))),
				Item[carried.usItem].usItemClass & IC_MONEY ? static_cast<std::uint32_t>(carried[0]->data.money.uiMoneyAmount) : 0u});
		}
		if (offer.question.items.empty() || !offer.question.thief.valid() || !offer.question.victim.valid()) return;
		steals.erase(std::remove_if(steals.begin(), steals.end(),
			[&](const StealOffer& other) { return other.question.thief == offer.question.thief; }), steals.end());
		offer.question.number = ++lastNumber;
		steals.push_back(std::move(offer));
	}
	catch (...) {}
}

void OfferDedicatedCoopParley(TacticalActor& merc, TacticalActor& target) noexcept
{
	try
	{
		ParleyOffer offer;
		offer.question.merc = GetJa2TacticalEntityId(merc);
		offer.question.target = GetJa2TacticalEntityId(target);
		offer.world = CaptureJa2TacticalWorld().worldGeneration;
		if (!offer.question.merc.valid() || !offer.question.target.valid()) return;
		if (gTacticalStatus.bBoxingState != NOT_BOXING) offer.question.about = CoopParley::AbandonFight;
		else offer.question.buttons = SurrenderOfferButtons(target, merc.identity().id());
		parleys.erase(std::remove_if(parleys.begin(), parleys.end(),
			[&](const ParleyOffer& other) { return other.question.merc == offer.question.merc; }), parleys.end());
		offer.question.number = ++lastNumber;
		parleys.push_back(offer);
	}
	catch (...) {}
}

bool DedicatedCoopSurgeryAgreed(const TacticalActor& medic, const TacticalActor& patient) noexcept
{
	if (consents.empty()) return false;
	const TacticalEntityId medicId = GetJa2TacticalEntityId(medic), patientId = GetJa2TacticalEntityId(patient);
	return std::any_of(consents.begin(), consents.end(),
		[&](const SurgeryConsent& consent) { return consent.medic == medicId && consent.patient == patientId; });
}

bool PriceDedicatedCoopWorldUse(TacticalActor& merc, CoopPointerAsk ask, INT32 grid, INT32& from, INT32& cost)
{
	from = NOWHERE;
	cost = -1;
	const auto person = [&]() -> TacticalActor* {
		const SoldierID there = WhoIsThere2(grid, merc.position().level());
		TacticalActor* const actor = there == NOBODY ? nullptr : InSector(GetJa2TacticalEntityDirectory().identity(there.i));
		return actor && actor != &merc && InSight(*actor) ? actor : nullptr;
	};
	switch (ask)
	{
		case CoopPointerAsk::Place:
		{
			const UINT8 action = PlaceAt(grid, merc.position().level());
			INT32 beside = NOWHERE;
			if (!action) return false;
			from = PlaceGrid(merc, grid, beside);
			const INT32 walk = WalkPoints(merc, from);
			if (walk < 0) return false;
			cost = walk + GetAPsForInteractiveAction(&merc, action);
			break;
		}
		case CoopPointerAsk::Steal:
		{
			TacticalActor* const victim = person();
			if (!victim || !MayRob(merc, *victim)) return false;
			cost = StealPoints(merc, *victim, from);
			break;
		}
		case CoopPointerAsk::Search:
			cost = SearchPoints(merc, grid, from);
			break;
		case CoopPointerAsk::Jump:
		case CoopPointerAsk::JumpHeld:
			if (!MayJump(merc, grid, ask == CoopPointerAsk::JumpHeld)) return false;
			cost = GetAPsToJumpOver(&merc);
			from = merc.position().gridNo();
			break;
		case CoopPointerAsk::Aid:
		{
			TacticalActor* const patient = person();
			if (!patient) return false;
			UINT8 direction = 0;
			INT32 treated = NOWHERE;
			from = AidGrid(merc, *patient, direction, treated);
			const INT32 walk = WalkPoints(merc, from);
			if (walk < 0) return false;
			cost = walk + TacticalActorMedicalSession::beginActionPointCost(merc);
			break;
		}
		case CoopPointerAsk::Exchange:
		{
			// ValidQuickExchangePosition: bystanders and militia right beside the merc, no animals.
			TacticalActor* const other = person();
			if (!other || (other->status().flags() & SOLDIER_ANIMAL) || other->roster().team() == gbPlayerNum ||
				!(other->aiBehavior().neutral() || (other->roster().team() == MILITIA_TEAM && other->roster().side() == 0)) ||
				PythSpacesAway(merc.position().gridNo(), grid) != 1 ||
				!SoldierTo3DLocationLineOfSightTest(&merc, grid, other->position().level(), 3, TRUE, CALC_FROM_ALL_DIRS) ||
				FindBestPath(&merc, grid, merc.position().level(), merc.movement().mode(), NO_COPYROUTE, PATH_IGNORE_PERSON_AT_DEST) != 1)
				return false;
			from = merc.position().gridNo();
			cost = 0;
			break;
		}
		default:
			return false;
	}
	return cost >= 0;
}

// ---- the pages ----

void WriteDedicatedCoopWorldUse(const CoopBookView& view, CoopBookPublisher& book)
{
	try
	{
		DropOldQuestions();
		if (!view.tactical || !IsJa2TacticalWorldLoaded())
		{
			book.truncate(CoopBookChapter::WorldUse, 0);
			return;
		}
		LookForPlaces(view.worldGeneration);
		CoopUsePlaces page;
		page.places = places.shown;
		CoopUseQuestions questions;
		for (const TacticalEntityId& id : view.mercs)
		{
			TacticalActor* const merc = InSector(id);
			if (!merc || page.mercs.size() == MaximumCoopUseMercs) continue;
			CoopUseSkill row;
			row.merc = id;
			if (!page.places.empty())
				for (std::uint8_t action = 1; action <= CoopUseActions; ++action)
					if (TacticalActorModifiers::interactiveActionSkill(*merc, action))
						row.actions = static_cast<std::uint8_t>(row.actions | (1u << (action - 1)));
			row.disguised = (merc->featureFlags().primaryFlags() & CovertClothes) != 0;
			page.mercs.push_back(row);
			// The hands came back from a team mate's pocket with one thing, or none.
			if ((merc->featureFlags().primaryFlags() & SOLDIER_ACCESSTEAMMEMBER) && GetJa2PendingTacticalCombatActions() == 0 &&
				merc->pendingAction().action() != MERC_STEAL)
				merc->featureFlags().primaryFlags() &= ~SOLDIER_ACCESSTEAMMEMBER;
		}
		for (const StealOffer& offer : steals) if (view.controls(offer.question.thief)) questions.steals.push_back(offer.question);
		for (const ParleyOffer& offer : parleys) if (view.controls(offer.question.merc)) questions.parleys.push_back(offer.question);
		std::vector<CoopXRayPerson> people;
		for (UINT32 slot = 0; slot < Ja2ActiveTacticalActorSlotCount(); ++slot)
		{
			const TacticalActor* const actor = ResolveJa2ActiveTacticalActorSlot(slot);
			// The radar shows the others anyway.
			if (!actor || !(actor->featureFlags().eventFlags() & SOLDIER_MISC_XRAYED) || actor->awareness().visibility() != -1 ||
				!actor->roster().inSector() || TileIsOutOfBounds(actor->position().gridNo())) continue;
			CoopXRayPerson person;
			person.tile = actor->position().gridNo();
			person.team = static_cast<std::uint8_t>(actor->roster().team());
			person.hostile = actor->roster().team() == CIV_TEAM && !actor->aiBehavior().neutral() &&
				actor->roster().side() != gbPlayerNum;
			person.helpless = actor->vitals().health() < OKLIFE || actor->collapseState().tactical();
			people.push_back(person);
		}
		CoopBookWriter bytes;
		WriteCoopUsePlaces(bytes, page);
		(void)book.write(CoopBookChapter::WorldUse, CoopWorldUsePage::Places, bytes.bytes());
		CoopBookWriter asked;
		WriteCoopUseQuestions(asked, questions);
		(void)book.write(CoopBookChapter::WorldUse, CoopWorldUsePage::Questions, asked.bytes());
		CoopBookWriter rays;
		WriteCoopXRay(rays, people);
		(void)book.write(CoopBookChapter::WorldUse, CoopWorldUsePage::XRay, rays.bytes());
	}
	catch (...) {}
}

// ---- the orders ----

// HandleItem with nothing in hand that has a use of its own.
CoopBookAnswer UseDedicatedCoopPlace(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopUseTile use;
		if (!ReadCoopUseTile(order.bytes, use) || TileIsOutOfBounds(use.tile)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, use.merc, answer);
		if (!merc) return answer;
		const UINT16 held = merc->inventory()[HANDPOS].usItem;
		if (held != NOTHING && Item[held].ubCursor != INVALIDCURS) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		const UINT8 action = merc->position().level() == use.level ? PlaceAt(use.tile, merc->position().level()) : UINT8(0);
		if (!action) return Refused(CoopUseReason::NothingThere);
		INT32 beside = NOWHERE;
		const INT32 from = PlaceGrid(*merc, use.tile, beside);
		const INT32 walk = WalkPoints(*merc, from);
		if (walk < 0) return Refused(CoopUseReason::NoPath);
		// Stock asks for the walk only and begins the rest with what is left; the player
		// saw the whole price.
		if (!Affords(*merc, walk + (action == INTERACTIVE_STRUCTURE_HACKABLE ? 0 : GetAPsForInteractiveAction(merc, action))))
			return Refused(CoopUseReason::TooFewPoints);
		Wake(*merc);
		SelectedMerc selected(*merc);
		if (from != merc->position().gridNo())
		{
			WalkUp(*merc, from, MERC_INTERACTIVEACTION, use.tile, action);
			return Applied();
		}
		const INT32 tile = PlaceAt(beside, merc->position().level()) == action ? beside : use.tile;
		return TacticalActorFieldOperations::performInteractiveAction(*merc, tile, action) ? Applied() :
			Refused(CoopUseReason::NotPossible);
	});
}

CoopBookAnswer RunDedicatedCoopSteal(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopUsePerson steal;
		if (!ReadCoopUsePerson(order.bytes, steal) || steal.choice) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, steal.merc, answer);
		if (!merc) return answer;
		TacticalActor* const victim = InSector(steal.person);
		if (!victim || !MayRob(*merc, *victim)) return Refused(CoopUseReason::Unavailable);
		if (victim->roster().team() == gbPlayerNum && !view.controls(steal.person)) return Refused(CoopUseReason::Theirs);
		INT32 from = NOWHERE;
		const INT32 points = StealPoints(*merc, *victim, from);
		if (points < 0 || WalkPoints(*merc, from) < 0) return Refused(CoopUseReason::NoPath);
		if (!Affords(*merc, points)) return Refused(CoopUseReason::TooFewPoints);
		Wake(*merc);
		SelectedMerc selected(*merc);
		return TacticalActorInteractions::beginSteal(*merc, *victim) ? Applied() : Refused(CoopUseReason::NotPossible);
	});
}

// The Take of stock's list (ItemPickupOK).
CoopBookAnswer TakeDedicatedCoopStolen(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopTakeStolen take;
		if (!ReadCoopTakeStolen(order.bytes, take)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		if (!view.controls(take.merc)) return Refused(CoopUseReason::Unavailable);
		const auto found = std::find_if(steals.begin(), steals.end(), [&](const StealOffer& offer) {
			return offer.question.number == take.number && offer.question.thief == take.merc;
		});
		if (found == steals.end() || !Holds(*found)) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		if (take.slots.empty())
		{
			LetGo(take.merc);
			steals.erase(found);
			return Applied();
		}
		CoopBookAnswer answer;
		// Not the players' moment: the list stays open.
		TacticalActor* const thief = Ready(view, take.merc, answer);
		if (!thief) return answer;
		TacticalActor* const victim = InSector(found->question.victim);
		if (!victim) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		std::vector<ITEM_POOL> pool;
		for (const std::uint8_t slot : take.slots)
		{
			const auto& items = found->question.items;
			const auto row = std::find_if(items.begin(), items.end(), [&](const CoopStolenItem& item) { return item.slot == slot; });
			if (row == items.end()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
			if (slot >= victim->inventory().size() || !victim->inventory()[slot].exists() || victim->inventory()[slot].usItem != row->item)
				continue; // no longer there
			ITEM_POOL one{};
			one.iItemIndex = slot;
			pool.push_back(one);
		}
		steals.erase(found);
		if (pool.empty())
		{
			LetGo(take.merc);
			return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		}
		for (std::size_t i = 0; i + 1 < pool.size(); ++i) pool[i].pNext = &pool[i + 1];
		const std::unique_ptr<BOOLEAN[]> chosen(new BOOLEAN[pool.size()]);
		std::fill_n(chosen.get(), pool.size(), BOOLEAN(TRUE));
		const UINT16 held = victim->inventory()[HANDPOS].usItem;
		SelectedMerc selected(*thief);
		SoldierStealItemFromSoldier(thief, victim, pool.data(), ITEM_PICKUP_SELECTION, victim->position().gridNo(),
			victim->position().level(), chosen.get());
		if (held != NOTHING && !victim->inventory()[HANDPOS].exists())
			(void)TacticalActorRangedActions::refreshAfterHandItemChange(*victim, held, NOTHING);
		LetGo(take.merc);
		return Applied();
	});
}

CoopBookAnswer SearchDedicatedCoopTile(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopUseTile use;
		if (!ReadCoopUseTile(order.bytes, use) || TileIsOutOfBounds(use.tile)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, use.merc, answer);
		if (!merc) return answer;
		if (AM_AN_EPC(merc)) return Refused(CoopUseReason::Escorted);
		// The mine flag there has a question of its own, on the player's own screen.
		if (merc->position().level() != use.level || (GetMapElement(use.tile).uiFlags & MAPELEMENT_PLAYER_MINE_PRESENT))
			return Refused(CoopUseReason::NotPossible);
		SelectedMerc selected(*merc);
		if (merc->morale().morale() < 30)
		{
			TacticalCharacterDialogue(merc, QUOTE_REFUSING_ORDER);
			return Refused(CoopUseReason::SaidIt);
		}
		INT32 from = NOWHERE;
		const INT32 points = SearchPoints(*merc, use.tile, from);
		if (points < 0) return Refused(CoopUseReason::NoPath);
		if (!Affords(*merc, points)) return Refused(CoopUseReason::TooFewPoints);
		Wake(*merc);
		// Stock's TacticalWorldItemPickupKind::SearchGrid.
		SoldierPickupItem(merc, NOTHING, use.tile, 0);
		return Applied();
	});
}

CoopBookAnswer RunDedicatedCoopJump(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopUseTile use;
		if (!ReadCoopUseTile(order.bytes, use) || TileIsOutOfBounds(use.tile)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, use.merc, answer);
		if (!merc) return answer;
		Wake(*merc);
		SelectedMerc selected(*merc);
		if (merc->position().level() != use.level || !MayJump(*merc, use.tile, use.held)) return Refused(CoopUseReason::NotPossible);
		if (!Affords(*merc, GetAPsToJumpOver(merc))) return Refused(CoopUseReason::TooFewPoints);
		BeginJumpTo(*merc, use.tile);
		return Applied();
	});
}

// Stock's Ctrl+. (TacticalFunctionSelectionMessageBoxCallBack).
CoopBookAnswer RunDedicatedCoopFunction(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopUseChoice use;
		if (!ReadCoopUseChoice(order.bytes, use)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, use.merc, answer);
		if (!merc) return answer;
		Wake(*merc);
		SelectedMerc selected(*merc);
		const bool peace = !IsJa2TacticalCombatActive() && !gTacticalStatus.fEnemyInSector;
		switch (static_cast<CoopUseFunction>(use.which))
		{
			case CoopUseFunction::Canteens:
				if (!peace) return Refused(CoopUseReason::EnemyNear);
				SectorFillCanteens();
				return Applied();
			case CoopUseFunction::TakeOff:
				TacticalActorCovertOps::strip(*merc);
				return Applied();
			case CoopUseFunction::ImproveGear:
				if (IsJa2TacticalCombatActive()) return Refused(CoopUseReason::EnemyNear);
			{
				const GearOf theirs(view);
				UpdateGear(&IsTheirMerc);
				return Applied();
			}
			case CoopUseFunction::MilitiaDrop:
			case CoopUseFunction::MilitiaPickUp:
				if (!gGameExternalOptions.fMilitiaUseSectorInventory) return Refused(CoopUseReason::NotPossible);
				// Stock's functions do nothing in a battle, without a word.
				if (IsJa2TacticalCombatActive()) return Refused(CoopUseReason::EnemyNear);
				if (static_cast<CoopUseFunction>(use.which) == CoopUseFunction::MilitiaDrop) TeamDropAll(MILITIA_TEAM);
				else TeamRestock(MILITIA_TEAM);
				return Applied();
			case CoopUseFunction::TestDisguise:
				if (!(merc->featureFlags().primaryFlags() & CovertClothes)) return Refused(CoopUseReason::NotPossible);
				TacticalActorCovertOps::runSelfTest(*merc);
				return Applied();
			default:
				return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		}
	});
}

CoopBookAnswer AnswerDedicatedCoopParley(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopParleyAnswer reply;
		if (!ReadCoopParleyAnswer(order.bytes, reply)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		if (!view.controls(reply.merc)) return Refused(CoopUseReason::Unavailable);
		const auto found = std::find_if(parleys.begin(), parleys.end(), [&](const ParleyOffer& offer) {
			return offer.question.number == reply.number && offer.question.merc == reply.merc;
		});
		if (found == parleys.end() || !Holds(*found)) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		const CoopParleyQuestion question = found->question;
		// Winning somebody over has a box of its own on the player's screen.
		const bool close = !reply.button || (question.about == CoopParley::Surrender && reply.button == 4 && (question.buttons & CoopParleyRecruit));
		if (close)
		{
			parleys.erase(found);
			return Applied();
		}
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, reply.merc, answer);
		if (!merc) return answer;
		TacticalActor* const target = InSector(question.target);
		parleys.erase(found);
		if (!target) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		if (question.about == CoopParley::AbandonFight)
		{
			if (reply.button == 1) TacticalActorInteractions::abandonBoxing();
			return Applied();
		}
		SelectedMerc selected(*merc);
		AnswerSurrenderOffer(*target, reply.button);
		return Applied();
	});
}

CoopBookAnswer RunDedicatedCoopAid(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopUsePerson aid;
		if (!ReadCoopUsePerson(order.bytes, aid)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const medic = Ready(view, aid.merc, answer);
		if (!medic) return answer;
		TacticalActor* const patient = InSector(aid.person);
		if (!patient || !InSight(*patient) || patient->position().level() != medic->position().level() ||
			(patient->status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER))) return Refused(CoopUseReason::Unavailable);
		const UINT16 kit = medic->inventory()[HANDPOS].usItem;
		if (kit == NOTHING || Item[kit].usItemClass != IC_MEDKIT || medic->identity().bodyType() > REGFEMALE)
			return Refused(CoopUseReason::NotPossible);
		Wake(*medic);
		SelectedMerc selected(*medic);
		return Aid(*medic, *patient, aid.choice);
	});
}

// What stock's Esc puts away once nobody walks: what the merc drags, then the weapon.
CoopBookAnswer PutDedicatedCoopAway(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopUseChoice use;
		if (!ReadCoopUseChoice(order.bytes, use)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, use.merc, answer);
		if (!merc) return answer;
		if (TacticalActorDragging::isDragging(*merc))
		{
			TacticalActorDragging::cancel(*merc);
			return Applied();
		}
		if (!WeaponReady(merc) || !(gAnimControl[merc->animationPlayback().state()].uiFlags & ANIM_STATIONARY)) return Applied();
		if (TacticalActorRangedActions::readyFacing(*merc, static_cast<std::uint8_t>(merc->position().direction()), true, false))
			HandleSight(merc, SIGHT_LOOK);
		return Applied();
	});
}

// Stock's F (DisplayRangeToTarget), for the player who asks and nobody else.
CoopBookAnswer AskDedicatedCoopRange(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopUseRange use;
		if (!ReadCoopUseRange(order.bytes, use) || TileIsOutOfBounds(use.place.tile)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		if (!view.tactical || !IsJa2TacticalWorldLoaded()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		TacticalActor* const merc = view.controls(use.place.merc) ? InSector(use.place.merc) : nullptr;
		if (!merc || merc->inventory().size() <= HANDPOS) return Refused(CoopUseReason::Unavailable);
		TacticalActor* const person = use.person.valid() ? InSector(use.person) : nullptr;
		if (person && !InSight(*person)) return Refused(CoopUseReason::Unavailable);
		SelectedMerc selected(*merc);
		gsInterfaceLevel = use.place.level;
		std::vector<std::wstring> lines;
		DescribeRangeToTarget(merc, person ? person->position().gridNo() : use.place.tile, person, lines);
		std::wstring text;
		for (const std::wstring& line : lines)
		{
			if (!text.empty()) text += L'\n';
			text += line;
		}
		return MakeCoopBookAnswer(CoopBookOutcome::Applied, text.c_str());
	});
}
