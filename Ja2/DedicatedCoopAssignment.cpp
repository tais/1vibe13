#include "DedicatedCoopAssignment.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalWorldAdapter.h"
#include "Assignments.h"
#include "Squads.h"
#include "Vehicles.h"
#include "Overhead.h"
#include "Isometric Utils.h"
#include "strategic.h"
#include "Soldier Profile Constants.h"
#include "Town Militia.h"
#include "Facilities.h"
#include "GameSettings.h"
#include "DedicatedCoopInventoryDiagnostic.h"
#include "strategicmap.h"
#include "Map Screen Helicopter.h"
#include "Queen Command.h"
#include "Soldier Create.h"
#include "Soldier Profile.h"
#include "Dialogue Control.h"
#include "NPC.h"
#include "Quests.h"

namespace
{
// Stock's UnEscortEPC for one person. On the map stock queues what they say and
// the event that takes them off the team, for a map screen the server does not
// run, so both happen here at once. In a sector stock starts their talk about it
// instead; here they stop following at once too.
bool LeaveEscortBehind(UINT8 profile)
{
	TacticalActor* const person = FindSoldierByProfileID(profile, TRUE);
	if (!person || person->employment().mercenaryType() != MERC_TYPE__EPC) return false;
	const bool here = IsJa2TacticalWorldLoaded() && person->roster().inSector();
	SetupProfileInsertionDataForSoldier(person);
	UINT16 quote = 0, fact = 0;
	if (GetInfoForAbandoningEPC(profile, &quote, &fact))
	{
		(void)PostNPCQuoteToMessageHistory(profile, quote);
		SetFactTrue(fact);
	}
	if (person->assignment().current() == VEHICLE) (void)TakeSoldierOutOfVehicle(person);
	const INT8 health = person->vitals().health(), maximum = person->vitals().maximumHealth();
	// Where they stood when the sector was unloaded; whoever never stood there
	// waits near the middle, where a merc's gear would lie (DismissDedicatedCoopMerc).
	const INT32 stood = person->deployment().strategicInsertionCode() == INSERTION_CODE_GRIDNO
		? static_cast<INT32>(person->deployment().strategicInsertionData()) : person->position().gridNo();
	if (!UnRecruitEPC(profile)) return false;
	auto& left = gMercProfiles[profile];
	left.bLife = health; left.bLifeMax = maximum;
	if (TileIsOutOfBounds(static_cast<INT32>(left.usStrategicInsertionData)))
		left.usStrategicInsertionData = TileIsOutOfBounds(stood) ? WORLD_ROWS / 2 * WORLD_COLS + WORLD_COLS / 2 : stood;
	// In a loaded sector stock's civilian stays where they are.
	if (here) return true;
	// Else they would now stand in a sector nobody has loaded until the next one
	// is unloaded. The profile has all that entering the sector needs.
	if (TacticalActor* const civilian = FindSoldierByProfileID(profile, FALSE); civilian && civilian->roster().team() == CIV_TEAM)
		(void)TacticalRemoveSoldier(civilian->identity().id());
	return true;
}
}

namespace
{
// Out of hiding among the enemies: the merc stands where they vanished, and stock lets the
// squad arrive in its own sector, which starts the battle if anybody is there to fight.
// (Stock also puts everybody of a loaded sector back where they came in; a squad that
// arrives in a loaded sector is put there by its arrival.)
void ArriveOutOfHiding(TacticalActor& merc)
{
	auto& deployment = merc.deployment();
	deployment.strategicInsertionCode() = INSERTION_CODE_GRIDNO;
	deployment.strategicInsertionData() = merc.longAction().contextGrid();
	GROUP* const group = GetGroup(deployment.groupId());
	if (!group) return;
	// An arrival that has to wait is put off from now on, not from the last journey.
	group->uiArrivalTime = GetWorldTotalMin();
	GroupArrivedAtSector(group->ubGroupID, TRUE, TRUE);
}
}

bool DedicatedCoopSquadChangeDeferred(const TacticalActor& merc) noexcept
{
	const INT8 assignment = merc.assignment().current();
	return assignment == VEHICLE && merc.deployment().vehicleId() == iHelicopterVehicleId &&
		NumNonPlayerTeamMembersInSector(merc.deployment().sectorX(), merc.deployment().sectorY(), ENEMY_TEAM) > 0;
}

DedicatedCoopAssignmentCode ApplyDedicatedCoopAssignment(TacticalEntityId identity, std::uint8_t kind,
	std::uint8_t parameter, bool inSector, bool clicked) noexcept
{
	using Code = DedicatedCoopAssignmentCode;
	using Kind = DedicatedCoopAssignmentKind;
	try
	{
		TacticalActor* const merc = identity.valid() ? ResolveJa2TacticalEntity(identity) : nullptr;
		// Whoever stands in the loaded sector takes only orders that know it: they
		// have to stop there first.
		if (inSector ? !IsJa2TacticalWorldLoaded() : IsJa2TacticalWorldLoaded() && merc && merc->roster().inSector())
			return Code::WorldLoaded;
		if (!merc || !merc->roster().active() || merc->roster().team() != OUR_TEAM ||
			merc->identity().profile() == NO_PROFILE || merc->vitals().health() <= 0 ||
			// Stock lets an unconscious merc only become a patient; the doctors
			// treat nobody else. Somebody escorted can be left behind like that too.
			(merc->vitals().health() < OKLIFE && static_cast<Kind>(kind) != Kind::Patient &&
				static_cast<Kind>(kind) != Kind::Unescort) ||
			IsCharacterInTransit(merc) || merc->assignment().current() == ASSIGNMENT_POW ||
			(inSector && !merc->roster().inSector()))
			return Code::MercUnavailable;
		if (merc->deployment().isBetweenSectors()) return Code::BetweenSectors;
		const INT8 before = merc->assignment().current();
		const auto settle = [&](bool changed) noexcept {
			if (!changed) return Code::Refused;
			// The map screen loop would re-evaluate idle mercs; the server has none.
			ReEvaluateEveryonesNothingToDo();
			return Code::Applied;
		};
		switch (static_cast<Kind>(kind))
		{
			case Kind::Squad:
			{
				if (parameter > NUMBER_OF_SQUADS) return Code::InvalidParameter;
				// A squad (the squad box), or any squad (the O key).
				const INT8 squad = static_cast<INT8>(static_cast<int>(parameter) - 1);
				if (squad < 0 ? before < ON_DUTY : before == squad) return Code::Unchanged;
				if (squad >= 0 && CanCharacterSquad(merc, squad) != CHARACTER_CAN_JOIN_SQUAD) return Code::Refused;
				if (DedicatedCoopSquadChangeDeferred(*merc)) return Code::Refused;
				// SquadMenuBtnCallback.
				merc->assignment().previous() = before;
				if (before == VEHICLE) (void)TakeSoldierOutOfVehicle(merc);
				const bool joined = squad < 0
					? AddCharacterToAnySquad(merc) != FALSE && merc->assignment().current() < ON_DUTY
					: AddCharacterToSquad(merc, squad) != FALSE && merc->assignment().current() == squad;
				if (!joined) return settle(false);
				if (before == VEHICLE)
					SetSoldierExitVehicleInsertionData(merc, merc->deployment().vehicleId(), merc->deployment().groupId());
				// The player has physically changed the squad: no desired squad remains.
				merc->assignment().mergeTraversalAllowance() = 0;
				merc->assignment().desiredSquad() = NO_ASSIGNMENT;
				if (SPY_LOCATION(before)) ArriveOutOfHiding(*merc);
				return settle(true);
			}
			case Kind::Doctor:
				if (before == DOCTOR) return Code::Unchanged;
				if (!CanCharacterDoctor(merc)) return Code::Refused;
				SetSoldierAssignment(merc, DOCTOR, 0, 0, 0);
				return settle(merc->assignment().current() == DOCTOR);
			case Kind::Patient:
				if (before == PATIENT) return Code::Unchanged;
				if (!CanCharacterPatient(merc)) return Code::Refused;
				SetSoldierAssignment(merc, PATIENT, 0, 0, 0);
				return settle(merc->assignment().current() == PATIENT);
			case Kind::Repair:
				// A merc who repairs a vehicle, the SAM site or the robot is sent back to the items.
				if (before == REPAIR && !merc->assignment().fixingSamSiteState() && !merc->assignment().fixingRobotState() &&
					merc->assignment().repairVehicleId() < 0) return Code::Unchanged;
				if (!CanCharacterRepair(merc)) return Code::Refused;
				// Items only, as the stock repair menu's plain entry does.
				SetSoldierAssignment(merc, REPAIR, FALSE, FALSE, -1);
				return settle(merc->assignment().current() == REPAIR);
			case Kind::TrainSelf:
			{
				if (parameter == 0 || parameter > NUM_TRAINABLE_STATS) return Code::InvalidParameter;
				const INT8 stat = static_cast<INT8>(parameter - 1);
				// Practising in a facility is something else: this ends it.
				if (before == TRAIN_SELF && merc->assignment().trainingStat() == stat && merc->assignment().facilityType() == -1)
					return Code::Unchanged;
				if (!CanCharacterTrainStat(merc, stat, TRUE, FALSE)) return Code::Refused;
				SetSoldierAssignment(merc, TRAIN_SELF, stat, 0, 0);
				return settle(merc->assignment().current() == TRAIN_SELF && merc->assignment().trainingStat() == stat);
			}
			case Kind::Rest:
				if (merc->assignment().isAsleep()) return Code::Unchanged;
				if (SetMercAsleep(merc, FALSE) == FALSE || !merc->assignment().isAsleep()) return settle(false);
				// TeamListSleepRegionBtnCallBack.
				if (clicked) HandleTrainingSleepSynchronize(merc);
				return settle(true);
			case Kind::Wake:
				if (!merc->assignment().isAsleep()) return Code::Unchanged;
				if (SetMercAwake(merc, FALSE, FALSE) == FALSE || merc->assignment().isAsleep()) return settle(false);
				if (clicked) HandleTrainingWakeSynchronize(merc);
				return settle(true);
			case Kind::Unescort:
			{
				// AssignmentMenuBtnCallback's Unescort: John and Mary only go together.
				const UINT8 profile = merc->identity().profile();
				if (merc->employment().mercenaryType() != MERC_TYPE__EPC || DedicatedCoopSquadChangeDeferred(*merc))
					return Code::Refused;
				if (!LeaveEscortBehind(profile)) return settle(false);
				if (profile == JOHN) (void)LeaveEscortBehind(MARY);
				else if (profile == MARY) (void)LeaveEscortBehind(JOHN);
				return settle(true);
			}
			case Kind::TrainMilitia:
			{
				// The co-op request is the confirmation the stock prompt asks for:
				// gate first, then pay the stock fee (if this session is unpaid),
				// then assign; the paid sector keeps the stock prompt from opening.
				// Parameter 1 says the player agreed to the fee: the militia box
				// asks stock's question first and closes it once its quote no
				// longer holds. Without it an unpaid sector is refused before
				// anything is paid. The O key's militia choice (until S2f retires
				// it) sends 1 without showing a fee, as it always paid at once.
				if (parameter > 1) return Code::InvalidParameter;
				if (before == TRAIN_TOWN) return Code::Unchanged;
				if (!CanCharacterTrainMilitia(merc))
				{
					// Opt-in (JA2_COOP_INVENTORY_DIAGNOSTIC=1): which stock rule said no.
					if (DedicatedCoopInventoryDiagnosticEnabled())
					{
						unsigned facilities = 0;
						const UINT8 sector = SECTOR(merc->deployment().sectorX(), merc->deployment().sectorY());
						for (UINT16 i = 0; i < NUM_FACILITY_TYPES; ++i)
							if (gFacilityLocations[sector][i].fFacilityHere) facilities += gFacilityTypes[i].ubMilitiaTrainersAllowed;
						(void)std::fprintf(stderr, "[coop-inventory] stage=militia-refused sector=%d,%d,%d volunteers=%d basic=%d "
							"loyalty=%d leadership=%d minimum=%d trainer-slots=%u elites-full=%d\n",
							int(merc->deployment().sectorX()), int(merc->deployment().sectorY()), int(merc->deployment().sectorZ()),
							int(GetVolunteerPool()), int(BasicCanCharacterTrainMilitia(merc)),
							int(DoesSectorMercIsInHaveSufficientLoyaltyToTrainMilitia(merc)), int(merc->statistics().leadership()),
							int(gGameExternalOptions.ubMinimumLeadershipToTrainMilitia), facilities,
							int(IsMilitiaTrainableFromSoldiersSectorMaxed(merc, ELITE_MILITIA)));
					}
					return Code::Refused;
				}
				if (parameter == 0 && DedicatedCoopMilitiaTrainingCost(merc) > 0) return Code::FeeNotAgreed;
				INT32 paid = 0;
				if (!PayForDedicatedCoopMilitiaTraining(merc, &paid)) return Code::InsufficientFunds;
				SetSoldierAssignment(merc, TRAIN_TOWN, 0, 0, 0);
				if (merc->assignment().current() != TRAIN_TOWN)
				{
					RefundDedicatedCoopMilitiaTraining(merc, paid);
					return Code::Refused;
				}
				return settle(true);
			}
		}
		return Code::InvalidParameter;
	}
	catch (...)
	{
		return Code::MercUnavailable;
	}
}
