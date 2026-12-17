#include "DedicatedCoopCampaignTeam.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "CampaignMercenaryPolicy.h"
#include "DedicatedCoopAssignment.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Merc Hiring.h"
#include "Overhead.h"
#include "PreBattle Interface.h"
#include "PreBattlePreparation.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "Strategic Movement.h"
#include "Strategic Pathing.h"
#include "Town Militia.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "Vehicles.h"
#include "mapscreen.h"
#include "strategicmap.h"
#include <algorithm>

namespace
{
// The sector stock's Destination column shows (GetMapscreenMercDestinationString):
// none for the dead, POWs and those away on a mission; the landing zone for
// mercs in transit; the last sector of a plotted path; else, between sectors,
// the sector the group is heading to. fromPath tells the destination sort
// (SortListOfMercsInTeamPanel case 4) that the path supplied it.
void Destination(TacticalActor& soldier, std::uint8_t& x, std::uint8_t& y, bool& fromPath) noexcept
{
	x = y = 0;
	fromPath = false;
	const INT8 assignment = soldier.assignment().current();
	if (assignment == ASSIGNMENT_DEAD || assignment == ASSIGNMENT_POW || assignment == ASSIGNMENT_MINIEVENT ||
		assignment == ASSIGNMENT_REBELCOMMAND || SPY_LOCATION(assignment) || soldier.vitals().health() == 0) return;
	INT32 sectorX = 0, sectorY = 0;
	if (assignment == IN_TRANSIT)
	{
		sectorX = gsMercArriveSectorX;
		sectorY = gsMercArriveSectorY;
	}
	else if (GetLengthOfMercPath(&soldier) > 0)
	{
		const INT16 sector = GetLastSectorIdInCharactersPath(&soldier);
		sectorX = sector % MAP_WORLD_X;
		sectorY = sector / MAP_WORLD_Y;
		fromPath = true;
	}
	else if (soldier.deployment().isBetweenSectors())
	{
		// Stock asserts the group exists; a capture never crashes the campaign.
		const GROUP* group = GetGroup(GetSoldierGroupId(&soldier));
		if (group == nullptr) return;
		sectorX = group->ubNextX;
		sectorY = group->ubNextY;
	}
	else return;
	if (!CoopSession::ValidCoopCampaignTeamSector(static_cast<std::uint8_t>(std::clamp<INT32>(sectorX, 0, 255)),
		static_cast<std::uint8_t>(std::clamp<INT32>(sectorY, 0, 255))))
	{
		fromPath = false;
		return;
	}
	x = static_cast<std::uint8_t>(sectorX);
	y = static_cast<std::uint8_t>(sectorY);
}

// DrawAssignment's training bar: the training assignments it draws for, and
// stock's progress (a UINT8, as stock keeps it) out of its maximum.
void TrainingBar(const TacticalActor& soldier, std::uint16_t& progress, std::uint16_t& maximum) noexcept
{
	progress = maximum = 0;
	const INT8 assignment = soldier.assignment().current();
	if (assignment < TRAIN_SELF || assignment > TRAIN_BY_OTHER || assignment == TRAIN_TEAMMATE) return;
	UINT8 value = 0;
	UINT16 limit = 100;
	const auto x = soldier.deployment().sectorX(), y = soldier.deployment().sectorY();
	const auto profile = soldier.identity().profile();
	if (assignment == TRAIN_TOWN)
	{
		if (x >= 1 && x <= 16 && y >= 1 && y <= 16) value = SectorInfo[SECTOR(x, y)].ubMilitiaTrainingPercentDone;
	}
	else if ((assignment == TRAIN_SELF || assignment == TRAIN_BY_OTHER) && profile < NUM_PROFILES)
	{
		const MERCPROFILESTRUCT& merc = gMercProfiles[profile];
		switch (soldier.assignment().trainingStat())
		{
			case STRENGTH: value = merc.sStrengthGain + 1; limit = gGameExternalOptions.usStrengthSubpointsToImprove; break;
			case AGILITY: value = merc.sAgilityGain + 1; limit = gGameExternalOptions.usAgilitySubpointsToImprove; break;
			case DEXTERITY: value = merc.sDexterityGain + 1; limit = gGameExternalOptions.usDexteritySubpointsToImprove; break;
			case HEALTH: value = merc.sLifeGain + 1; limit = gGameExternalOptions.usHealthSubpointsToImprove; break;
			case MARKSMANSHIP: value = merc.sMarksmanshipGain + 1; limit = gGameExternalOptions.usMarksmanshipSubpointsToImprove; break;
			case LEADERSHIP: value = merc.sLeadershipGain + 1; limit = gGameExternalOptions.usLeadershipSubpointsToImprove; break;
			case MECHANICAL: value = merc.sMechanicGain + 1; limit = gGameExternalOptions.usMechanicalSubpointsToImprove; break;
			case MEDICAL: value = merc.sMedicalGain + 1; limit = gGameExternalOptions.usMedicalSubpointsToImprove; break;
			case EXPLOSIVE_ASSIGN: value = merc.sExplosivesGain + 1; limit = gGameExternalOptions.usExplosivesSubpointsToImprove; break;
			default: break;
		}
	}
	// A zero maximum would divide by zero in stock's bar: draw none.
	if (!limit) return;
	progress = value;
	maximum = limit;
}

// The assignment menu (S2c): stock's checks behind its lines, for a merc
// stock gives the main or EPC box (alive, no vehicle, no POW). They only read
// the merc, the sector's mercs and their pockets.
void WorkOutMenuChecks(TacticalActor& soldier, CoopSession::CoopCampaignTeamMember& member) noexcept
{
	namespace Menu = CoopSession::CoopCampaignAssignMenu;
	member.assignMenu = member.trainable = 0;
	const auto check = [&member](BOOLEAN allowed, std::uint16_t bit) noexcept {
		if (allowed != FALSE) member.assignMenu = static_cast<std::uint16_t>(member.assignMenu | bit);
	};
	check(CanCharacterOnDuty(&soldier), Menu::OnDuty);
	check(CanCharacterDoctor(&soldier), Menu::Doctor);
	check(CanCharacterDoctorButDoesntHaveMedKit(&soldier), Menu::DoctorNoKit);
	check(CanCharacterPatient(&soldier), Menu::Patient);
	check(CanCharacterRepair(&soldier), Menu::Repair);
	check(CanCharacterRepairButDoesntHaveARepairkit(&soldier), Menu::RepairNoKit);
	check(DoesCharacterHaveAnyItemsToRepairInAnyPass(&soldier), Menu::RepairItems);
	check(CanCharacterPractise(&soldier), Menu::Practise);
	static_assert(NUM_TRAINABLE_STATS == CoopSession::CoopCampaignTrainableStats, "stock's trainable stats");
	for (INT8 stat = HEALTH; stat < NUM_TRAINABLE_STATS; ++stat)
		if (CanCharacterTrainStat(&soldier, stat, TRUE, FALSE) != FALSE)
			member.trainable = static_cast<std::uint16_t>(member.trainable | (1u << stat));
}

// The militia box (S2e, HandleShadingOfLinesForMilitiaMenu and
// MilitiaMenuBtnCallback): its Train line's two checks, and for a merc who
// passes the basic one why the error report refuses and the fee stock's
// question asks (the server charges that fee when the player agrees). They
// read the merc, the sector and the team but no pockets, so every capture
// works them out for every merc: the question quotes the fee as it stands,
// and a sector whose paid session ended asks again at once.
void WorkOutMilitiaChecks(TacticalActor& soldier, CoopSession::CoopCampaignTeamMember& member) noexcept
{
	namespace Menu = CoopSession::CoopCampaignAssignMenu;
	member.assignMenu = static_cast<std::uint16_t>(member.assignMenu & ~(Menu::TrainMilitia | Menu::TrainMilitiaBasic));
	member.militiaRefusal = member.militiaValue = 0;
	member.militiaFee = 0;
	if (BasicCanCharacterTrainMilitia(&soldier) == FALSE) return;
	member.assignMenu = static_cast<std::uint16_t>(member.assignMenu | Menu::TrainMilitiaBasic);
	if (CanCharacterTrainMilitia(&soldier) != FALSE)
		member.assignMenu = static_cast<std::uint16_t>(member.assignMenu | Menu::TrainMilitia);
	static_assert(MILITIA_TRAINING_REFUSED_ENEMIES == CoopSession::CoopCampaignMilitiaRefusal::Enemies &&
		MILITIA_TRAINING_REFUSED_LOYALTY == CoopSession::CoopCampaignMilitiaRefusal::Loyalty &&
		MILITIA_TRAINING_REFUSED_TRAINERS == CoopSession::CoopCampaignMilitiaRefusal::Trainers, "stock's militia refusals");
	UINT8 trainers = 0;
	member.militiaRefusal = MilitiaTrainingRefusal(&soldier, &trainers);
	if (member.militiaRefusal == MILITIA_TRAINING_REFUSED_TRAINERS) member.militiaValue = trainers;
	else if (member.militiaRefusal == MILITIA_TRAINING_REFUSED_FULL)
	{
		const UINT8 town = GetTownIdForSector(soldier.deployment().sectorX(), soldier.deployment().sectorY());
		member.militiaValue = town != BLANK_SECTOR && town < MAX_TOWNS ? town : 0;
	}
	member.militiaFee = static_cast<std::uint32_t>(std::clamp<INT32>(DedicatedCoopMilitiaTrainingCost(&soldier), 0, 0x7FFFFFFF));
}

// Stock's repair checks look through every sector-mate's pockets, so working
// out every merc's menu checks on every capture (at least twice a server
// frame) would cost a square of the team each time. A capture works them out
// for a merc new to the team at once and for MenuChecksPerCapture others in
// turn; the rest keep the ones from earlier captures. They are display only
// (the server checks every order again), so a line may lag a change by a few
// frames. The militia checks (WorkOutMilitiaChecks) are not cached.
struct MenuChecks
{
	TacticalEntityId actor{};
	std::uint16_t assignMenu = 0, trainable = 0;
};
constexpr std::size_t MenuChecksPerCapture = 2;
std::array<MenuChecks, CoopSession::MaximumCoopCampaignTeamMembers> MenuCache{};
std::size_t MenuCacheCount = 0, MenuTurn = 0;
}

const char* CaptureDedicatedCoopCampaignTeam(CoopSession::CoopCampaignTeam& output) noexcept
{
	using namespace CoopSession;
	auto& repository = GetJa2SoldierRepository();
	const auto first = gTacticalStatus.Team[OUR_TEAM].bFirstID.i;
	const auto last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	if (first > last || last >= repository.capacity()) return "invalid player team bounds";
	const CampaignMercenaryPolicy policy(GetGameContext().capabilities());
	CoopCampaignTeam captured;
	captured.available = true;
	std::array<TacticalActor*, MaximumCoopCampaignTeamMembers> menuSoldiers{};
	// The squad box (S2d): stock's squad size, the squads CreateSquadBox lists
	// and their headcounts.
	static_assert(NUMBER_OF_SQUADS == CoopCampaignSquads && NUMBER_OF_SOLDIERS_PER_SQUAD == CoopCampaignMostSquadSize,
		"stock's squads");
	static_assert(CHARACTER_CANT_JOIN_SQUAD_ALREADY_IN_IT + 7 == CoopCampaignSquadJoin::AlreadyIn &&
		CHARACTER_CANT_JOIN_SQUAD + 7 == CoopCampaignSquadJoin::Cannot && CHARACTER_CAN_JOIN_SQUAD + 7 == CoopCampaignSquadJoin::Can,
		"stock's squad results");
	// A squad size outside stock's squads (a bad SQUAD_SIZE in the ini, which
	// the hiring path refuses too) lists no squads rather than invalidate the
	// whole team.
	if (gGameOptions.ubSquadSize >= 1 && gGameOptions.ubSquadSize <= NUMBER_OF_SOLDIERS_PER_SQUAD)
	{
		captured.squadSize = gGameOptions.ubSquadSize;
		captured.squadLines = static_cast<std::uint8_t>(std::min<UINT32>(GetLastSquadListedInSquadMenu() + 1, NUMBER_OF_SQUADS));
		for (INT8 squad = 0; squad < NUMBER_OF_SQUADS; ++squad)
			captured.squadCount[static_cast<std::size_t>(squad)] = static_cast<std::uint8_t>(NumberOfPeopleInSquad(squad));
	}
	// ReBuildCharactersList: the active soldiers of the player team, in slot order.
	for (std::size_t slot = first; slot <= last; ++slot)
	{
		TacticalActor* soldier = repository.resolve(slot);
		if (!soldier || !repository.contains(slot, *soldier)) return "invalid player team slot";
		if (!soldier->roster().active()) continue;
		if (soldier->roster().team() != OUR_TEAM) return "invalid player team slot";
		if (captured.memberCount == captured.members.size()) return "team capacity exceeded";
		auto& member = captured.members[captured.memberCount++];
		member.actor = GetJa2TacticalEntityId(*soldier);
		if (!member.actor.valid() || ResolveJa2TacticalEntity(member.actor) != soldier)
			return "unresolved team member identity";
		member.profile = soldier->identity().profile();
		member.assignment = soldier->assignment().current();
		const auto& deployment = soldier->deployment();
		if (deployment.sectorX() >= 1 && deployment.sectorX() <= 16 && deployment.sectorY() >= 1 &&
			deployment.sectorY() <= 16 && deployment.sectorZ() >= 0 && deployment.sectorZ() <= 13)
		{
			member.x = static_cast<std::uint8_t>(deployment.sectorX());
			member.y = static_cast<std::uint8_t>(deployment.sectorY());
			member.z = static_cast<std::uint8_t>(deployment.sectorZ());
		}
		member.betweenSectors = deployment.isBetweenSectors();
		Destination(*soldier, member.destinationX, member.destinationY, member.destinationFromPath);
		member.life = static_cast<std::uint8_t>(std::max<INT8>(soldier->vitals().health(), 0));
		member.lifeMax = static_cast<std::uint8_t>(std::max<INT8>(soldier->vitals().maximumHealth(), 0));
		// The pre-battle panel's BP and COND columns (GetSoldierConditionInfo)
		// and, while a battle waits for the players, its two lists' split
		// (RenderPreBattleInterface asks PlayerMercInvolvedInThisCombat).
		member.breath = static_cast<std::uint8_t>(std::clamp<INT8>(soldier->vitals().breath(), 0, 100));
		member.condition = NativeSoldierConditionIndex(*soldier);
		member.involved = IsHeadlessPreBattleActive() && PlayerMercInvolvedInThisCombat(soldier) != FALSE;
		if (member.assignment == VEHICLE && deployment.vehicleId() >= 0 && deployment.vehicleId() < ubNumberOfVehicles &&
			deployment.vehicleId() < 255 && pVehicleList != nullptr)
		{
			member.vehicle = static_cast<std::uint8_t>(deployment.vehicleId() + 1);
			member.vehicleType = pVehicleList[deployment.vehicleId()].ubVehicleType;
		}
		member.asleep = soldier->assignment().isAsleep();
		member.sleepChangeable = CanChangeSleepStatusForSoldier(soldier) != FALSE;
		member.facility = soldier->assignment().facilityType() != -1;
		// GetMapscreenMercDepartureString shows a time for these contracts;
		// GetContractExpiryTime sorts these by their end.
		const bool slay = policy.isProfile(member.profile, CampaignProfileCode::Role::Slay);
		const bool aim = soldier->employment().mercenaryType() == MERC_TYPE__AIM_MERC;
		member.timedContract = slay || (!policy.usesUnfinishedBusinessRules() && aim);
		member.contractSortTimed = !policy.usesUnfinishedBusinessRules() && (aim || slay);
		member.contractEnd = soldier->employment().endTime();
		member.contractDays = static_cast<std::uint16_t>(std::clamp<INT32>(soldier->employment().totalLength(), 0, 10000));
		member.assignmentDone = soldier->assignment().assignmentCompleteAndIdle();
		member.powLocationKnown = (soldier->featureFlags().secondaryFlags() & SOLDIER_MERC_POW_LOCATIONKNOWN) != 0;
		member.vehicleActor = (soldier->status().flags() & SOLDIER_VEHICLE) != 0;
		member.tacticalVehicle = soldier->vehicleState().tacticalVehicleId() != 0;
		// The contract menu (CanExtendContractForCharSlot, CreateContractBox).
		member.aimMerc = aim;
		member.vehiclePassengers = member.vehicleActor &&
			DoesVehicleHaveAnyPassengers(soldier->vehicleState().tacticalVehicleId()) != FALSE;
		if (aim && member.profile < NUM_PROFILES)
		{
			const MERCPROFILESTRUCT& merc = gMercProfiles[member.profile];
			const auto price = [](INT64 value) noexcept {
				return static_cast<std::uint32_t>(std::clamp<INT64>(value, 0, 0x7FFFFFFF));
			};
			member.salary = {price(merc.sSalary), price(merc.uiWeeklySalary), price(merc.uiBiWeeklySalary)};
		}
		member.epc = soldier->employment().mercenaryType() == MERC_TYPE__EPC;
		if (!member.vehicleActor && member.life > 0 && member.assignment != ASSIGNMENT_POW &&
			member.assignment != ASSIGNMENT_DEAD)
		{
			menuSoldiers[captured.memberCount - 1] = soldier;
			// The squad box's lines: CanCharacterSquad only reads the squads'
			// places, moves, vehicles and headcounts, cheap enough for every
			// capture. A change co-op leaves out is a squad the merc can't join.
			const bool deferred = DedicatedCoopSquadChangeDeferred(*soldier);
			for (std::uint8_t squad = 0; squad < captured.squadLines; ++squad)
			{
				INT8 join = CanCharacterSquad(soldier, static_cast<INT8>(squad));
				if (deferred && join == CHARACTER_CAN_JOIN_SQUAD) join = CHARACTER_CANT_JOIN_SQUAD;
				member.squadJoin[squad] = static_cast<std::uint8_t>(join + 7);
			}
		}
		TrainingBar(*soldier, member.progress, member.progressMax);
	}
	// The assignment menu's checks: new mercs at once, a few others in turn
	// from MenuTurn, the rest as the last capture had them; the militia
	// checks for everyone.
	std::size_t worked = 0, cached = 0;
	std::array<MenuChecks, MaximumCoopCampaignTeamMembers> menuCache{};
	for (std::size_t step = 0; step < captured.memberCount; ++step)
	{
		const std::size_t index = (MenuTurn + step) % captured.memberCount;
		if (menuSoldiers[index] == nullptr) continue;
		auto& member = captured.members[index];
		const auto known = std::find_if(MenuCache.begin(), MenuCache.begin() + MenuCacheCount,
			[&member](const MenuChecks& entry) { return entry.actor == member.actor; });
		if (known == MenuCache.begin() + MenuCacheCount || worked++ < MenuChecksPerCapture)
			WorkOutMenuChecks(*menuSoldiers[index], member);
		else
		{
			member.assignMenu = known->assignMenu;
			member.trainable = known->trainable;
		}
		menuCache[cached++] = {member.actor, member.assignMenu, member.trainable};
		WorkOutMilitiaChecks(*menuSoldiers[index], member);
	}
	std::sort(captured.members.begin(), captured.members.begin() + captured.memberCount,
		[](const CoopCampaignTeamMember& a, const CoopCampaignTeamMember& b) { return a.actor.slot < b.actor.slot; });
	// Validate the projection with temporary stamps. The session ledger owns
	// real stamps; capture never reads or advances clocks or simulation state.
	captured.sessionEpoch = 1; captured.revision = 1;
	if (!ValidCoopCampaignTeam(captured)) return "invalid team projection";
	captured.sessionEpoch = 0; captured.revision = 0;
	output = captured;
	MenuCache = menuCache;
	MenuCacheCount = cached;
	MenuTurn = captured.memberCount ? (MenuTurn + MenuChecksPerCapture) % captured.memberCount : 0;
	return nullptr;
}
