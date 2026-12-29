#include "DedicatedCoopMapCharacter.h"

#include "Assignments.h"
#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopAssignments.h"
#include "DedicatedCoopContract.h"
#include "DedicatedCoopMapOrders.h"
#include "Game Clock.h"
#include "Overhead.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Strategic Movement.h"
#include "Strategic Pathing.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Vehicles.h"
#include "mapscreen.h"

#include <algorithm>
#include <cstdio>

using namespace CoopSession;

namespace
{
using AssignCode = DedicatedCoopAssignmentCode;
using AssignKind = DedicatedCoopAssignmentKind;

std::uint8_t KindOfVehicle(INT32 vehicle) noexcept
{
	return pVehicleList && vehicle >= 0 && vehicle < ubNumberOfVehicles && pVehicleList[vehicle].fValid ? pVehicleList[vehicle].ubVehicleType : 0;
}

TacticalActor* OnTeam(const TacticalEntityId& id) noexcept
{
	TacticalActor* const merc = id.valid() ? ResolveJa2TacticalEntity(id) : nullptr;
	return merc && merc->roster().active() && merc->roster().team() == OUR_TEAM && merc->identity().profile() != NO_PROFILE ? merc : nullptr;
}

bool Went(AssignCode code) noexcept { return code == AssignCode::Applied || code == AssignCode::Unchanged; }

// Stock counts neither a vehicle among the selected nor who cannot go to sleep at all.
bool Counts(const CoopMapGroupOrder& order, TacticalActor& merc)
{
	if (merc.status().flags() & SOLDIER_VEHICLE) return false;
	const auto kind = static_cast<AssignKind>(order.kind);
	return order.what != CoopMapGroupWork::Assignment || (kind != AssignKind::Rest && kind != AssignKind::Wake) ||
		CanChangeSleepStatusForSoldier(&merc) != FALSE;
}

// Which merc's training the player's yes pays for.
std::uint8_t ParameterFor(const CoopMapGroupOrder& order, bool first) noexcept
{
	if (static_cast<AssignKind>(order.kind) != AssignKind::TrainMilitia) return order.parameter;
	return order.parameter == CoopMapFeesOfAll ? std::uint8_t{1} : first ? order.parameter : std::uint8_t{0};
}

// The same for one of the others.
bool Follow(const CoopBookView& view, const CoopBookOrder& bytes, const CoopMapGroupOrder& order, TacticalActor& merc)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(merc);
	if (order.what == CoopMapGroupWork::Assignment)
	{
		CoopBookAnswer refusal;
		return Went(AssignDedicatedCoopMapMerc(view, id, order.kind, ParameterFor(order, false), refusal, false));
	}
	CoopAssignOrder work = order.work;
	work.merc = id;
	work.x = static_cast<std::uint8_t>(merc.deployment().sectorX());
	work.y = static_cast<std::uint8_t>(merc.deployment().sectorY());
	work.z = static_cast<std::uint8_t>(merc.deployment().sectorZ());
	CoopBookWriter written;
	WriteCoopAssignOrder(written, work);
	CoopBookOrder one = bytes;
	one.kind = CoopAssignWorkOrder;
	one.bytes = written.bytes();
	return RunDedicatedCoopAssignOrder(view, one).outcome == CoopBookOutcome::Applied;
}

// Stock asks each of them in turn (ContractMenuBtnCallback); whoever does not want to says so.
// The clicked merc is judged as in an order for them alone.
CoopBookAnswer Extend(const CoopBookView& view, const CoopMapGroupOrder& order)
{
	using Code = DedicatedCoopContractCode;
	std::vector<TacticalEntityId> mercs{order.first};
	mercs.insert(mercs.end(), order.others.begin(), order.others.end());
	unsigned extended = 0;
	Code why = Code::NotAimMerc;
	for (const TacticalEntityId& id : mercs)
	{
		const TacticalActor* const merc = OnTeam(id);
		if (!merc || (id != order.first && view.ownedByOther(id)) || merc->employment().mercenaryType() != MERC_TYPE__AIM_MERC) continue;
		const Code code = ExtendDedicatedCoopContract(id, order.kind);
		if (code == Code::Applied) ++extended;
		else if (why == Code::NotAimMerc) why = code;
	}
	std::printf("[dedicated] contract order for %zu mercs, length %u: %u extended\n", mercs.size(), unsigned(order.kind), extended);
	std::fflush(stdout);
	return MakeCoopBookAnswer(extended ? CoopBookOutcome::Applied : CoopBookOutcome::Refused, nullptr, static_cast<std::uint32_t>(why));
}
}

CoopMapCharacter CaptureCoopMapCharacter(TacticalActor& merc)
{
	CoopMapCharacter row;
	row.merc = GetJa2TacticalEntityId(merc);
	row.body = static_cast<std::uint8_t>(merc.identity().bodyType());
	if (merc.status().flags() & SOLDIER_VEHICLE)
	{
		const INT32 vehicle = merc.vehicleState().tacticalVehicleId();
		row.vehicle = vehicle >= 0 ? static_cast<std::uint8_t>(vehicle + 1) : std::uint8_t{1};
		row.vehicleType = KindOfVehicle(vehicle);
	}
	const auto& assignment = merc.assignment();
	row.facility = assignment.facilityType() < 0 ? std::int16_t{-1} : static_cast<std::int16_t>(assignment.facilityType());
	const int stat = assignment.trainingStat();
	row.trainingStat = stat >= 0 && stat < CoopCampaignTrainableStats ? static_cast<std::uint8_t>(stat) : std::uint8_t{0};
	if (assignment.isFixingRobot()) row.repair = CoopMapRepair::Robot;
	else if (assignment.isFixingSamSite()) row.repair = CoopMapRepair::SamSite;
	else if (assignment.repairVehicleId() != -1)
	{
		row.repair = CoopMapRepair::Vehicle;
		row.repairVehicle = KindOfVehicle(assignment.repairVehicleId());
	}
	// DrawCharacterInfo's two arrivals.
	const UINT8 group = GetSoldierGroupId(&merc);
	if (assignment.current() == IN_TRANSIT) row.arrival = merc.deployment().arrivalTime();
	else if (PlayerIDGroupInMotion(group))
		row.arrival = GetWorldTotalMin() + static_cast<UINT32>((std::max)(CalculateTravelTimeOfGroupId(group), 0));
	const auto& employment = merc.employment();
	row.insured = employment.lifeInsurance() > 0;
	row.deposit = employment.medicalDeposit() > 0;
	row.lastContract = static_cast<std::uint8_t>(employment.lastContractType());
	row.startDay = employment.startTime();
	if (merc.identity().profile() < NUM_PROFILES)
	{
		const MERCPROFILESTRUCT& profile = gMercProfiles[merc.identity().profile()];
		row.salary = {static_cast<std::int32_t>(profile.sSalary), static_cast<std::int32_t>(profile.uiWeeklySalary),
			static_cast<std::int32_t>(profile.uiBiWeeklySalary)};
		row.depositSum = profile.sMedicalDepositAmount;
		row.unpaidDays = profile.iMercMercContractLength;
	}
	return row;
}

void WriteDedicatedCoopMapCharacter(const CoopBookView& view, CoopBookPublisher& book)
{
	// Stock's map opens over a loaded sector too. While one loads the last page stays.
	if (!view.map()) return;
	std::vector<CoopMapCharacter> mercs;
	auto& repository = GetJa2SoldierRepository();
	const std::size_t last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	for (std::size_t slot = gTacticalStatus.Team[OUR_TEAM].bFirstID.i; slot <= last && slot < repository.capacity(); ++slot)
	{
		TacticalActor* const merc = repository.resolve(slot);
		if (!merc || !merc->roster().active() || merc->roster().team() != OUR_TEAM || !GetJa2TacticalEntityId(*merc).valid()) continue;
		mercs.push_back(CaptureCoopMapCharacter(*merc));
		mercs.back().mine = !view.ownedByOther(mercs.back().merc);
	}
	CoopBookWriter page;
	if (!mercs.empty()) WriteCoopMapCharacters(page, mercs);
	(void)book.write(CoopBookChapter::MapCharacter, CoopMapCharacterPage, page.bytes());
}

CoopBookAnswer RunDedicatedCoopMapGroup(const CoopBookView& view, const CoopBookOrder& bytes)
{
	try
	{
		CoopMapGroupOrder order;
		if (!ReadCoopMapGroupOrder(bytes.bytes, order)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		if (!view.map()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		if (!OnTeam(order.first)) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		if (order.what == CoopMapGroupWork::Contract) return Extend(view, order);

		CoopBookAnswer answer = MakeCoopBookAnswer(CoopBookOutcome::Applied);
		bool firstWent = true;
		if (order.what == CoopMapGroupWork::Work)
		{
			CoopBookWriter written;
			WriteCoopAssignOrder(written, order.work);
			CoopBookOrder one = bytes;
			one.kind = CoopAssignWorkOrder;
			one.bytes = written.bytes();
			answer = RunDedicatedCoopAssignOrder(view, one);
		}
		else
		{
			// Leaving somebody escorted behind is one person's own.
			if (static_cast<AssignKind>(order.kind) == AssignKind::Unescort) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
			CoopBookAnswer refusal;
			const AssignCode code = AssignDedicatedCoopMapMerc(view, order.first, order.kind, ParameterFor(order, true), refusal);
			// The loaded sector keeps them from it: nobody does it, and the player hears why.
			if (code == AssignCode::WorldLoaded || code == AssignCode::OthersMerc)
				return MakeCoopBookAnswer(code == AssignCode::WorldLoaded ? CoopBookOutcome::NotNow : CoopBookOutcome::Refused,
					refusal.text.empty() ? nullptr : refusal.text.c_str(), static_cast<std::uint32_t>(code));
			// In stock a sleeper who does not wake up keeps none of the others in bed; then
			// it does not tell about the others either.
			const auto kind = static_cast<AssignKind>(order.kind);
			firstWent = Went(code);
			if (!firstWent && kind != AssignKind::Rest && kind != AssignKind::Wake)
				return MakeCoopBookAnswer(CoopBookOutcome::Refused, nullptr, static_cast<std::uint32_t>(code));
		}
		if (answer.outcome != CoopBookOutcome::Applied) return answer;
		unsigned done = 0, cannot = 0;
		for (const TacticalEntityId& id : order.others)
		{
			TacticalActor* const merc = OnTeam(id);
			// Gone since the click, or the other player's: neither did what was asked.
			if (!merc || view.ownedByOther(id)) { ++cannot; continue; }
			if (!Counts(order, *merc)) continue;
			if (Follow(view, bytes, order, *merc)) ++done;
			else ++cannot;
		}
		std::printf("[dedicated] map order for several mercs: %u more did it, %u could not\n", done, cannot);
		std::fflush(stdout);
		answer.text = JoinCoopMapGroupAnswer(answer.text, firstWent && cannot != 0);
		return answer;
	}
	catch (...)
	{
		return MakeCoopBookAnswer(CoopBookOutcome::Refused);
	}
}
