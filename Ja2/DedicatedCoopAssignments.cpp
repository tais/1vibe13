#include "DedicatedCoopAssignments.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopBattleMenus.h"
#include "DedicatedCoopMapOrders.h"
#include "DedicatedCoopQuestions.h"
#include "DedicatedCoopRuntime.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopVehicles.h"
#include "Facilities.h"
#include "Font Control.h"
#include "GameSettings.h"
#include "Items.h"
#include "LaptopSave.h"
#include "Map Screen Helicopter.h"
#include "Map Screen Interface.h"
#include "MessageBoxScreen.h"
#include "Overhead.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorRadio.h"
#include "TacticalActorSkills.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Town Militia.h"
#include "Vehicles.h"
#include "mapscreen.h"
#include "message.h"
#include "strategic.h"
#include "strategicmap.h"

#include <Multiplayer/CoopAssignments.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>

// Stock's words. The numbers below are the lines of the text files.
extern STR16 New113HAMMessage[];
extern STR16 gzFacilityAssignmentStrings[];
extern STR16 gzLateLocalizedString[];
extern STR16 pAttributeMenuStrings[];
extern STR16 pMilitiaConfirmStrings[];
extern STR16 pPrisonerMenuStrings[];
extern STR16 pRepairStrings[];
extern STR16 pSnitchMenuStrings[];
extern STR16 pSnitchSectorMenuStrings[];
extern STR16 pSnitchToggleMenuStrings[];
extern STR16 pSquadMenuStrings[];
extern STR16 pTrainingMenuStrings[];
extern STR16 szDiseaseText[];
extern STR16 szSpyText[];
extern CHAR16 pTownNames[MAX_TOWNS][MAX_TOWN_NAME_LENGHT];

using namespace CoopSession;

namespace
{
constexpr std::size_t CostPerHourWords = 13;       // New113HAMMessage: "This facility costs %d per hour..."
constexpr std::size_t DiagnosisWords = 14;         // szDiseaseText: the first of the disease box's three lines
constexpr std::size_t VehicleFullWords = 18;       // gzLateLocalizedString: "The %s is full!"
constexpr std::size_t CancelWords = 17;            // szDiseaseText: the cancel line of the newer boxes
constexpr unsigned MostMoveItemSectors = 31;       // twice, and the cancel line: a box takes 64
// Two mercs a turn: a whole team is rebuilt in a few seconds, and a merc just worked on at once.
constexpr unsigned MenusPerTurn = 2;

DedicatedCoopBoxCapture* boxCapture = nullptr;

using Shade = CoopAssignShade;
using Work = CoopAssignWork;
using Box = CoopAssignBox;

const wchar_t* Words(const CHAR16* text) noexcept { return text ? text : L""; }

bool SameSector(const TacticalActor& merc, INT16 x, INT16 y, INT8 z) noexcept
{
	return merc.deployment().sectorX() == x && merc.deployment().sectorY() == y && merc.deployment().sectorZ() == z;
}

template <class Do>
void ForEachMerc(Do&& act)
{
	SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID;
	const SoldierID last = gTacticalStatus.Team[OUR_TEAM].bLastID;
	for (; id <= last; ++id)
	{
		TacticalActor* const merc = GetJa2SoldierRepository().resolve(id);
		if (merc && merc->roster().active()) act(*merc);
	}
}

// Who stock's map screen opens its assignment menu for, apart from what the menu itself
// says no to: ApplyDedicatedCoopAssignment has the same gate.
bool MayWork(const TacticalActor& merc) noexcept
{
	return merc.roster().active() && merc.roster().team() == OUR_TEAM && !(merc.status().flags() & SOLDIER_VEHICLE) &&
		merc.identity().profile() != NO_PROFILE && merc.vitals().health() > 0 &&
		!IsCharacterInTransit(const_cast<TacticalActor*>(&merc)) && merc.assignment().current() != ASSIGNMENT_POW &&
		merc.assignment().current() != ASSIGNMENT_DEAD && !merc.deployment().isBetweenSectors();
}

// Stock opens this menu on its map screen, which shows over a loaded sector too, and in a
// sector that is won over somebody who stands in it. Whoever stands in a battle has none.
bool HasMenu(const TacticalActor& merc, const CoopBookView& view)
{
	return view.map() && MayWork(merc) && DedicatedCoopMapMercNow(view, merc) != DedicatedCoopMapMerc::Fighting;
}

// Stock asks about surgery when somebody starts to doctor or to lie down. Only then the
// two lines are this chapter's: else the order stays the plain campaign action.
bool DoctorMayOperate(TacticalActor& merc)
{
	return gGameOptions.fNewTraitSystem &&
		NUM_SKILL_TRAITS(&merc, DOCTOR_NT) >= gSkillTraitValues.ubDONumberTraitsNeededForSurgery &&
		CanCharacterDoctor(&merc) && GetNumberThatCanBeDoctored(&merc, HEALABLE_EVER, FALSE, FALSE, TRUE) > 0;
}
bool PatientMayBeOperated(TacticalActor& merc)
{
	if (!gGameOptions.fNewTraitSystem || merc.vitals().healableInjury() < 100 || !CanCharacterPatient(&merc)) return false;
	bool doctor = false;
	ForEachMerc([&](const TacticalActor& other) {
		doctor = doctor || (&other != &merc && IS_DOCTOR(other.assignment().current()) && !other.deployment().isBetweenSectors() &&
			SameSector(other, merc.deployment().sectorX(), merc.deployment().sectorY(), merc.deployment().sectorZ()));
	});
	return doctor;
}

bool RepairsVehicles(TacticalActor& merc, INT32 vehicle)
{
	return vehicle >= 0 && vehicle < ubNumberOfVehicles && pVehicleList[vehicle].fValid && vehicle != iHelicopterVehicleId &&
		IsThisVehicleAccessibleToSoldier(&merc, vehicle);
}

bool FacilityHere(const TacticalActor& merc, unsigned type) noexcept
{
	return merc.deployment().sectorX() > 0 && merc.deployment().sectorY() > 0 && type < NUM_FACILITY_TYPES &&
		gFacilityLocations[SECTOR(merc.deployment().sectorX(), merc.deployment().sectorY())][type].fFacilityHere &&
		gFacilityTypes[type].ubTotalStaffLimit;
}

bool SnitchWork(unsigned work) noexcept
{
	return work == FAC_PRISON_SNITCH || work == FAC_SPREAD_PROPAGANDA || work == FAC_SPREAD_PROPAGANDA_GLOBAL ||
		work == FAC_GATHER_RUMOURS;
}

// The sectors stock's Move items box lists: those of the merc's town and right beside it,
// ours and quiet. False when the merc is not in a town.
bool MoveItemsFrom(const TacticalActor& merc, std::vector<std::uint8_t>& sectors)
{
	sectors.clear();
	const UINT8 town = GetTownIdForSector(merc.deployment().sectorX(), merc.deployment().sectorY());
	if (town == BLANK_SECTOR) return false;
	for (unsigned sector = 0; sector < 256; ++sector)
	{
		const INT16 x = SECTORX(sector), y = SECTORY(sector);
		if (!SectorOursAndPeaceful(x, y, 0) || (x == merc.deployment().sectorX() && y == merc.deployment().sectorY())) continue;
		const UINT8 there = GetTownIdForSector(x, y);
		const bool beside = there == BLANK_SECTOR &&
			(GetTownIdForSector((std::min)(static_cast<INT16>(x + 1), static_cast<INT16>(MAP_WORLD_X - 2)), y) == town ||
			 GetTownIdForSector((std::max)(static_cast<INT16>(x - 1), static_cast<INT16>(1)), y) == town ||
			 GetTownIdForSector(x, (std::min)(static_cast<INT16>(y + 1), static_cast<INT16>(MAP_WORLD_Y - 2))) == town ||
			 GetTownIdForSector(x, (std::max)(static_cast<INT16>(y - 1), static_cast<INT16>(1))) == town);
		if (there == town || beside) sectors.push_back(static_cast<std::uint8_t>(sector));
		if (sectors.size() >= MostMoveItemSectors) break;
	}
	return true;
}

class MenuWriter
{
public:
	explicit MenuWriter(Box first) { menu.boxes.push_back({first, 0, {}}); }

	// The number of a new box, or 0 when there is no room for another.
	std::uint8_t open(Box kind, std::uint8_t key = 0)
	{
		if (menu.boxes.size() >= MaximumCoopAssignBoxes) return 0;
		menu.boxes.push_back({kind, key, {}});
		return static_cast<std::uint8_t>(menu.boxes.size() - 1);
	}
	void order(std::uint8_t box, const wchar_t* text, Shade shade, Work work, unsigned a = 0, unsigned b = 0, unsigned c = 0)
	{
		CoopAssignLine line;
		line.shade = shade;
		line.act = CoopAssignAct::Order;
		line.work = work;
		line.a = static_cast<std::uint8_t>(a);
		line.b = static_cast<std::uint8_t>(b);
		line.c = static_cast<std::uint8_t>(c);
		add(box, text, std::move(line));
	}
	// A box could not be opened when `opens` is 0: the line stays without one.
	void opens(std::uint8_t box, const wchar_t* text, Shade shade, std::uint8_t opens)
	{
		CoopAssignLine line;
		line.shade = shade;
		line.act = opens ? CoopAssignAct::Open : CoopAssignAct::Nothing;
		line.opens = opens;
		add(box, text, std::move(line));
	}
	void dead(std::uint8_t box, const wchar_t* text, Shade shade)
	{
		CoopAssignLine line;
		line.shade = shade;
		add(box, text, std::move(line));
	}
	void cancel(std::uint8_t box, const wchar_t* text)
	{
		CoopAssignLine line;
		line.shade = Shade::Green;
		line.act = CoopAssignAct::Close;
		add(box, text, std::move(line));
	}
	// The last line of box 0 gets its number in stock's box: that box leaves lines out.
	void place(unsigned number) { menu.boxes[0].lines.back().place = static_cast<std::uint8_t>(number); }

	CoopAssignMenu menu;

private:
	void add(std::uint8_t box, const wchar_t* text, CoopAssignLine line)
	{
		auto& lines = menu.boxes[box].lines;
		if (lines.size() >= MaximumCoopAssignLines) return;
		line.place = static_cast<std::uint8_t>(lines.size());
		line.text = Words(text);
		lines.push_back(std::move(line));
	}
};

// Stock's box of nine stats: a click trains the merc, a teammate, or lets a teammate train them.
std::uint8_t StatsBox(MenuWriter& menu, TacticalActor& merc, Work work, std::uint8_t key)
{
	const std::uint8_t box = menu.open(Box::Attribute, key);
	if (!box) return 0;
	const BOOLEAN self = work != Work::TrainTeammate, teammate = work == Work::TrainTeammate;
	for (INT8 stat = 0; stat < NUM_TRAINABLE_STATS; ++stat)
	{
		if (CanCharacterTrainStat(&merc, stat, self, teammate))
			menu.order(box, pAttributeMenuStrings[stat], Shade::Green, work, stat);
		else menu.dead(box, pAttributeMenuStrings[stat], Shade::Gray);
	}
	menu.cancel(box, pAttributeMenuStrings[NUM_TRAINABLE_STATS]);
	return box;
}

// HandleShadingOfLinesForTrainingMenu and TrainingMenuBtnCallback.
std::uint8_t TrainingBox(MenuWriter& menu, TacticalActor& merc)
{
	enum { Self, Workers, Teammates, ByOther, Cancel };
	const std::uint8_t box = menu.open(Box::Training);
	if (!box) return 0;
	if (CanCharacterPractise(&merc))
		menu.opens(box, pTrainingMenuStrings[Self], Shade::Green, StatsBox(menu, merc, Work::TrainSelf, 0));
	else menu.dead(box, pTrainingMenuStrings[Self], Shade::Gray);
	if (CanCharacterTrainWorkers(&merc)) menu.order(box, pTrainingMenuStrings[Workers], Shade::Green, Work::TrainWorkers);
	else menu.dead(box, pTrainingMenuStrings[Workers], Shade::Yellow);
	if (CanCharacterTrainTeammates(&merc))
		menu.opens(box, pTrainingMenuStrings[Teammates], Shade::Green, StatsBox(menu, merc, Work::TrainTeammate, 1));
	else menu.dead(box, pTrainingMenuStrings[Teammates], Shade::Gray);
	if (CanCharacterBeTrainedByOther(&merc))
		menu.opens(box, pTrainingMenuStrings[ByOther], Shade::Green, StatsBox(menu, merc, Work::TrainByOther, 2));
	else menu.dead(box, pTrainingMenuStrings[ByOther], Shade::Gray);
	menu.cancel(box, pTrainingMenuStrings[Cancel]);
	return box;
}

// DisplayRepairMenu and HandleShadingOfLinesForRepairMenu.
std::uint8_t RepairBox(MenuWriter& menu, TacticalActor& merc)
{
	enum { Items, SamSite, Cancel, Robot };
	const std::uint8_t box = menu.open(Box::Repair);
	if (!box) return 0;
	const bool kit = FindToolkit(&merc) != NO_SLOT;
	const auto line = [&](const wchar_t* text, bool can, Work work, unsigned a = 0) {
		if (can && kit) menu.order(box, text, Shade::Green, work, a);
		else menu.dead(box, text, Shade::Gray);
	};
	for (INT32 vehicle = 0; vehicle < ubNumberOfVehicles; ++vehicle)
		if (RepairsVehicles(merc, vehicle))
			line(gNewVehicle[pVehicleList[vehicle].ubVehicleType].NewVehicleStrings, CanCharacterRepairVehicle(&merc, vehicle) != FALSE,
				Work::RepairVehicle, static_cast<unsigned>(vehicle));
	const INT16 x = merc.deployment().sectorX(), y = merc.deployment().sectorY();
	const INT8 z = merc.deployment().sectorZ();
	if (IsThisSectorASAMSector(x, y, z) && IsTheSAMSiteInSectorRepairable(x, y, z))
		line(pRepairStrings[SamSite], CanSoldierRepairSAM(&merc) != FALSE, Work::RepairSam);
	if (IsRobotInThisSector(x, y, z)) line(pRepairStrings[Robot], CanCharacterRepairRobot(&merc) != FALSE, Work::RepairRobot);
	if (DoesCharacterHaveAnyItemsToRepairInAnyPass(&merc)) menu.order(box, pRepairStrings[Items], Shade::Green, Work::RepairItems);
	else menu.dead(box, pRepairStrings[Items], Shade::Gray);
	menu.cancel(box, pRepairStrings[Cancel]);
	return box;
}

// DisplayVehicleMenu and HandleShadingOfLinesForVehicleMenu. A click on a full one says so.
std::uint8_t VehicleBox(MenuWriter& menu, TacticalActor& merc)
{
	const std::uint8_t box = menu.open(Box::Vehicle);
	if (!box) return 0;
	for (INT32 vehicle = 0; vehicle < ubNumberOfVehicles && vehicle <= 0xFF; ++vehicle)
		if (IsThisVehicleAccessibleToSoldier(&merc, vehicle))
			menu.order(box, gNewVehicle[pVehicleList[vehicle].ubVehicleType].NewVehicleStrings,
				IsEnoughSpaceInVehicle(vehicle) ? Shade::Green : Shade::Yellow, Work::BoardVehicle, static_cast<unsigned>(vehicle));
	menu.cancel(box, pSquadMenuStrings[SQUAD_MENU_CANCEL]);
	return box;
}

// The three snitch boxes.
std::uint8_t SnitchBox(MenuWriter& menu, TacticalActor& merc)
{
	enum { Toggle, Sector, Cancel };
	const std::uint8_t box = menu.open(Box::Snitch);
	if (!box) return 0;
	const std::uint8_t toggle = menu.open(Box::SnitchToggle);
	if (toggle)
	{
		enum { On, Off, CalmOn, CalmOff, CancelToggle };
		const auto flags = merc.featureFlags().secondaryFlags();
		const auto line = [&](unsigned at, bool now, Work work) {
			if (now) menu.dead(toggle, pSnitchToggleMenuStrings[at], Shade::Gray);
			else menu.order(toggle, pSnitchToggleMenuStrings[at], Shade::Green, work);
		};
		const bool off = (flags & SOLDIER_SNITCHING_OFF) != 0, calmOff = (flags & SOLDIER_PREVENT_MISBEHAVIOUR_OFF) != 0;
		line(On, !off, Work::SnitchOn);
		line(Off, off, Work::SnitchOff);
		line(CalmOn, !calmOff, Work::SnitchCalmOn);
		line(CalmOff, calmOff, Work::SnitchCalmOff);
		menu.cancel(toggle, pSnitchToggleMenuStrings[CancelToggle]);
	}
	const std::uint8_t sector = menu.open(Box::SnitchSector);
	const bool propaganda = CanCharacterSpreadPropaganda(&merc) != FALSE, rumours = CanCharacterGatherInformation(&merc) != FALSE;
	if (sector)
	{
		enum { Propaganda, Rumours, CancelSector };
		if (propaganda) menu.order(sector, pSnitchSectorMenuStrings[Propaganda], Shade::Green, Work::Propaganda);
		else menu.dead(sector, pSnitchSectorMenuStrings[Propaganda], Shade::Gray);
		if (rumours) menu.order(sector, pSnitchSectorMenuStrings[Rumours], Shade::Green, Work::Rumours);
		else menu.dead(sector, pSnitchSectorMenuStrings[Rumours], Shade::Gray);
		menu.cancel(sector, pSnitchSectorMenuStrings[CancelSector]);
	}
	menu.opens(box, pSnitchMenuStrings[Toggle], Shade::Green, toggle);
	// Gray when the merc can do neither here; stock opens the box all the same.
	menu.opens(box, pSnitchMenuStrings[Sector], propaganda || rumours ? Shade::Green : Shade::Gray, sector);
	menu.cancel(box, pSnitchMenuStrings[Cancel]);
	return box;
}

std::uint8_t MoveItemsBox(MenuWriter& menu, TacticalActor& merc)
{
	const std::uint8_t box = menu.open(Box::MoveItems);
	if (!box) return 0;
	std::vector<std::uint8_t> sectors;
	(void)MoveItemsFrom(merc, sectors);
	for (unsigned gear = 0; gear < (gGameExternalOptions.fMilitiaUseSectorInventory ? 2u : 1u); ++gear)
		for (const std::uint8_t sector : sectors)
		{
			CHAR16 name[64] = {}, text[MaximumCoopAssignLineText + 1] = {};
			GetShortSectorString(SECTORX(sector), SECTORY(sector), name);
			// Stock has no translation of this line either.
			(void)sgp_swprintf(text, std::size(text), gear ? L"%s - No militia gear" : L"%s", name);
			menu.order(box, text, Shade::Green, Work::MoveItems, sector, gear);
		}
	menu.cancel(box, szDiseaseText[CancelWords]);
	return box;
}

// DisplayFacilityAssignmentMenu and HandleShadingOfLinesForFacilityAssignmentMenu. Stock
// answers a click on a yellow or gray line too: the box says why the merc can't.
std::uint8_t FacilityWorkBox(MenuWriter& menu, TacticalActor& merc, unsigned type)
{
	const std::uint8_t box = menu.open(Box::FacilityWork, static_cast<std::uint8_t>(type));
	if (!box) return 0;
	bool found = false;
	for (unsigned work = 0; work < NUM_FACILITY_ASSIGNMENTS; ++work)
	{
		if (!gFacilityTypes[type].AssignmentData[work].ubStaffLimit) continue;
		found = true;
		const wchar_t* const words = Words(gzFacilityAssignmentStrings[work]);
		const Shade can = CanCharacterFacility(&merc, static_cast<UINT8>(type), static_cast<UINT8>(work)) ? Shade::Green : Shade::Yellow;
		// Both do nothing in stock: the click asks for a facility and a work above 0.
		if (!type || work == FAC_AMBIENT) menu.dead(box, words, can);
		else if (work == FAC_REPAIR_VEHICLE)
		{
			CHAR16 text[MaximumCoopAssignLineText + 1] = {};
			bool vehicles = false;
			for (INT32 vehicle = 0; vehicle < ubNumberOfVehicles; ++vehicle)
			{
				if (!pVehicleList[vehicle].fValid || !IsThisVehicleAccessibleToSoldier(&merc, vehicle)) continue;
				(void)sgp_swprintf(text, std::size(text), words, gNewVehicle[pVehicleList[vehicle].ubVehicleType].NewVehicleStrings);
				menu.order(box, text, can, Work::Facility, type, work, static_cast<unsigned>(vehicle) + 1);
				vehicles = true;
			}
			if (vehicles) continue;
			(void)sgp_swprintf(text, std::size(text), words, L"Vehicle");
			menu.dead(box, text, Shade::Gray);
		}
		else if (work == FAC_REPAIR_ROBOT)
		{
			if (IsRobotInThisSector(merc.deployment().sectorX(), merc.deployment().sectorY(), merc.deployment().sectorZ()))
				menu.order(box, words, can, Work::Facility, type, work);
		}
		else if (SnitchWork(work))
		{
			if (CanCharacterSnitch(&merc)) menu.order(box, words, can, Work::Facility, type, work);
		}
		else if (work == FAC_PATIENT)
			menu.order(box, words, CanCharacterPatient(&merc) ? Shade::Green : Shade::Gray, Work::Facility, type, work);
		else menu.order(box, words, can, Work::Facility, type, work);
	}
	if (!found) { menu.menu.boxes.pop_back(); return 0; }
	menu.cancel(box, pSquadMenuStrings[ON_DUTY]);
	return box;
}

constexpr std::uint32_t InterrogationFlags[] = {SOLDIER_INTERROGATE_ADMIN, SOLDIER_INTERROGATE_TROOP, SOLDIER_INTERROGATE_ELITE,
	SOLDIER_INTERROGATE_OFFICER, SOLDIER_INTERROGATE_GENERAL, SOLDIER_INTERROGATE_CIVILIAN};
static_assert(std::size(InterrogationFlags) == PRISONER_MENU_CANCEL && PRISONER_MENU_ADMIN == 0);

void PrisonersBox(MenuWriter& menu, const TacticalActor& merc)
{
	const std::uint8_t box = menu.open(Box::Prisoners);
	if (!box) return;
	// Stock grays the chosen kind and still takes a click on it, which keeps it and closes the menu.
	for (unsigned kind = 0; kind < std::size(InterrogationFlags); ++kind)
		menu.order(box, pPrisonerMenuStrings[kind],
			merc.featureFlags().secondaryFlags() & InterrogationFlags[kind] ? Shade::Gray : Shade::Green, Work::Interrogate, kind);
	menu.cancel(box, pPrisonerMenuStrings[PRISONER_MENU_CANCEL]);
}

std::uint8_t FacilityBox(MenuWriter& menu, TacticalActor& merc, bool& prison)
{
	const std::uint8_t box = menu.open(Box::Facility);
	if (!box) return 0;
	for (unsigned type = 0; type < NUM_FACILITY_TYPES; ++type)
	{
		if (!FacilityHere(merc, type)) continue;
		menu.opens(box, gFacilityTypes[type].szFacilityName, Shade::Green, FacilityWorkBox(menu, merc, type));
		prison = prison || gFacilityTypes[type].AssignmentData[FAC_INTERROGATE_PRISONERS].ubStaffLimit;
	}
	// No facility here, and stock opens no box.
	if (menu.menu.boxes[box].lines.empty()) { menu.menu.boxes.pop_back(); return 0; }
	menu.cancel(box, pSquadMenuStrings[ON_DUTY]);
	return box;
}

// HandleShadingOfLinesForAssignmentMenus: the lines a merc can't use are left out, and
// stay gray. Squads, militia, items to repair without a box and the escorted people's own
// lines came before this chapter and stay with the campaign's team list.
CoopAssignMenu MenuOf(TacticalActor& merc)
{
	const bool escorted = merc.employment().mercenaryType() == MERC_TYPE__EPC;
	MenuWriter menu(escorted ? Box::Epc : Box::Main);
	menu.menu.merc = GetJa2TacticalEntityId(merc);
	menu.menu.x = static_cast<std::uint8_t>(merc.deployment().sectorX());
	menu.menu.y = static_cast<std::uint8_t>(merc.deployment().sectorY());
	menu.menu.z = static_cast<std::uint8_t>(merc.deployment().sectorZ());
	const auto order = [&](unsigned place, Work work, Shade shade = Shade::Green) {
		menu.order(0, nullptr, shade, work);
		menu.place(place);
	};
	const auto opens = [&](unsigned place, std::uint8_t box) {
		menu.opens(0, nullptr, Shade::Green, box);
		menu.place(place);
	};
	if (PatientMayBeOperated(merc)) order(escorted ? EPC_MENU_PATIENT : ASSIGN_MENU_PATIENT, Work::Patient);
	if (DedicatedCoopMayRide(merc) == CoopVehicleRefusal::None && AnyAccessibleVehiclesInSoldiersSector(&merc))
		opens(escorted ? EPC_MENU_VEHICLE : ASSIGN_MENU_VEHICLE, VehicleBox(menu, merc));
	if (escorted) return std::move(menu.menu);
	const bool ground = merc.deployment().sectorZ() == 0;
	if (DoctorMayOperate(merc)) order(ASSIGN_MENU_DOCTOR, Work::Doctor);
	if (CanCharacterDiagnoseDisease(&merc))
	{
		// HandleShadingOfLinesForDiseaseMenu leaves all three green, whether there is anything to do or not.
		const std::uint8_t box = menu.open(Box::Disease);
		if (box)
		{
			menu.order(box, szDiseaseText[DiagnosisWords], Shade::Green, Work::Diagnose);
			menu.order(box, szDiseaseText[DiagnosisWords + 1], Shade::Green, Work::TreatSector);
			menu.order(box, szDiseaseText[DiagnosisWords + 2], Shade::Green, Work::Bury);
			menu.cancel(box, szDiseaseText[CancelWords]);
		}
		opens(ASSIGN_MENU_DOCTOR_DIAGNOSIS, box);
	}
	if (ground && CanCharacterRepair(&merc)) opens(ASSIGN_MENU_REPAIR, RepairBox(menu, merc));
	if (BasicCanCharacterAssignment(&merc, TRUE) && TacticalActorRadio::canUse(merc)) order(ASSIGN_MENU_RADIO_SCAN, Work::RadioScan);
	if (CanCharacterSnitch(&merc)) opens(ASSIGN_MENU_SNITCH, SnitchBox(menu, merc));
	if (CanCharacterPractise(&merc))
	{
		opens(ASSIGN_MENU_TRAIN, TrainingBox(menu, merc));
		opens(ASSIGN_MENU_MOVE_ITEMS, ground ? MoveItemsBox(menu, merc) : std::uint8_t{0});
	}
	if (CanCharacterFortify(&merc)) order(ASSIGN_MENU_FORTIFY, Work::Fortify);
	if (CanCharacterSpyAssignment(&merc))
	{
		const std::uint8_t box = menu.open(Box::Spy);
		if (box)
		{
			menu.order(box, szSpyText[0], Shade::Green, Work::SpyConceal);
			menu.order(box, szSpyText[1], Shade::Green, Work::SpyIntel);
			menu.cancel(box, szDiseaseText[CancelWords]);
		}
		opens(ASSIGN_MENU_SPY, box);
	}
	if (CanCharacterAdministration(&merc))
		order(ASSIGN_MENU_ADMINISTRATION, Work::Administration,
			GetNumberofAdministratableMercs(merc.deployment().sectorX(), merc.deployment().sectorY()) > 0 ? Shade::Green : Shade::Yellow);
	if (CanCharacterExplore(&merc)) order(ASSIGN_MENU_EXPLORATION, Work::Exploration);
	if (BasicCanCharacterFacility(&merc))
	{
		bool prison = false;
		opens(ASSIGN_MENU_FACILITY, FacilityBox(menu, merc, prison));
		if (prison) PrisonersBox(menu, merc);
	}
	return std::move(menu.menu);
}

// The menus as both players see them, a few mercs brought up to date a turn. An entry is a
// page: a merc keeps theirs while others come and go, or every squad that starts to walk
// would send the menus of everybody behind it again. An entry of nobody is an empty page.
struct MenuShelf
{
	struct Entry { TacticalEntityId merc{}; std::vector<std::uint8_t> bytes; };
	std::vector<Entry> entries;
	std::size_t next = 0;
	std::chrono::steady_clock::time_point turn{};

	static std::vector<std::uint8_t> Bytes(TacticalActor& merc)
	{
		CoopBookWriter page;
		WriteCoopAssignMenu(page, MenuOf(merc));
		return page.size() <= MaximumCoopBookPageBytes ? page.bytes() : std::vector<std::uint8_t>{};
	}
	void refresh(const CoopBookView& view)
	{
		for (Entry& entry : entries)
		{
			const TacticalActor* const merc = entry.merc.valid() ? ResolveJa2TacticalEntity(entry.merc) : nullptr;
			if (!merc || !HasMenu(*merc, view)) entry = {};
		}
		// Whoever joins gets a menu at once, on the first free page.
		ForEachMerc([&](TacticalActor& merc) {
			const TacticalEntityId id = GetJa2TacticalEntityId(merc);
			if (!HasMenu(merc, view) || std::any_of(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.merc == id; })) return;
			auto page = std::find_if(entries.begin(), entries.end(), [](const Entry& entry) { return !entry.merc.valid(); });
			if (page == entries.end())
			{
				if (entries.size() >= 0xFFu - CoopAssignFirstMenuPage) return;
				page = entries.insert(entries.end(), Entry{});
			}
			page->bytes = Bytes(merc);
			page->merc = id;
		});
		while (!entries.empty() && !entries.back().merc.valid()) entries.pop_back();
		const auto at = std::chrono::steady_clock::now();
		// Two players ask one after the other: the work is done once.
		if (entries.empty() || at - turn < std::chrono::milliseconds(200)) return;
		turn = at;
		unsigned done = 0;
		for (std::size_t looked = 0; looked < entries.size() && done < MenusPerTurn; ++looked)
		{
			next = (next + 1) % entries.size();
			TacticalActor* const merc = entries[next].merc.valid() ? ResolveJa2TacticalEntity(entries[next].merc) : nullptr;
			if (!merc) continue;
			entries[next].bytes = Bytes(*merc);
			++done;
		}
	}
	// An order may have changed anybody in the sector: the shown menus follow at once.
	void refreshSector(INT16 x, INT16 y, const CoopBookView& view)
	{
		for (Entry& entry : entries)
		{
			TacticalActor* const merc = entry.merc.valid() ? ResolveJa2TacticalEntity(entry.merc) : nullptr;
			if (merc && HasMenu(*merc, view) && merc->deployment().sectorX() == x && merc->deployment().sectorY() == y) entry.bytes = Bytes(*merc);
		}
	}
};
MenuShelf menus;

// A question of stock's that waits for the players.
struct OpenQuestion
{
	enum class About : std::uint8_t { Prisoners, Militia };
	About about = About::Prisoners;
	CoopAssignQuestion shown;
	INT16 x = 0, y = 0;
	// Prisoners: where the entries lead (a prison's sector, below 0 on the spot), who they
	// are, and the prison that keeps them until somebody answers.
	std::vector<INT16> places;
	std::array<INT16, PRISONER_MAX> prisoners{};
	INT16 kept = -1;
	// Militia: the mercs who trained them.
	std::vector<TacticalEntityId> trainers;
	INT32 cost = 0;
};
std::vector<OpenQuestion> questions;
std::uint32_t lastQuestion = 0;

std::uint32_t NextQuestion() noexcept { return ++lastQuestion ? lastQuestion : ++lastQuestion; }

void TellPlayers(const CHAR16* text) { ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s", text); }

TacticalActor* TrainerStillThere(const OpenQuestion& question)
{
	for (const TacticalEntityId& id : question.trainers)
	{
		TacticalActor* const merc = ResolveJa2TacticalEntity(id);
		if (merc && MayWork(*merc) && merc->vitals().health() >= OKLIFE && SameSector(*merc, question.x, question.y, 0)) return merc;
	}
	return nullptr;
}

// Town Militia's PayMilitiaBeforeContinue questions, as far as the first refusal. False
// when there is nothing (more) to ask.
bool WordMilitiaQuestion(OpenQuestion& question)
{
	TacticalActor* const trainer = TrainerStillThere(question);
	const INT32 cost = trainer ? DedicatedCoopMilitiaTrainingCost(trainer) : 0;
	// Nobody is left there, or a player's own order has paid for the next training.
	if (!trainer || cost <= 0) return false;
	if (question.shown.number && question.cost == cost) return true;
	const UINT8 town = GetTownIdForSector(question.x, question.y);
	CHAR16 text[512] = {}, sector[128] = {};
	GetSectorIDString(question.x, question.y, 0, sector, TRUE);
	if (!DoesSectorMercIsInHaveSufficientLoyaltyToTrainMilitia(trainer))
	{
		(void)sgp_swprintf(text, std::size(text), pMilitiaConfirmStrings[9], pTownNames[town], gGameExternalOptions.iMinLoyaltyToTrain);
		TellPlayers(text);
		return false;
	}
	if (IsMilitiaTrainableFromSoldiersSectorMaxed(trainer, ELITE_MILITIA))
	{
		(void)sgp_swprintf(text, std::size(text), pMilitiaConfirmStrings[10], town == BLANK_SECTOR ? sector : pTownNames[town]);
		TellPlayers(text);
		return false;
	}
	if (LaptopSaveInfo.iCurrentBalance < cost)
	{
		(void)sgp_swprintf(text, std::size(text), pMilitiaConfirmStrings[8], cost);
		TellPlayers(text);
		return false;
	}
	(void)sgp_swprintf(text, std::size(text), pMilitiaConfirmStrings[3], sector, pMilitiaConfirmStrings[4], cost);
	question.shown.text = text;
	question.shown.number = NextQuestion();
	question.cost = cost;
	return true;
}

// The prisoners who still wait in the prison that keeps them.
std::array<INT16, PRISONER_MAX> StillKept(const OpenQuestion& question) noexcept
{
	std::array<INT16, PRISONER_MAX> here = question.prisoners;
	if (question.kept > 0)
		for (std::size_t kind = 0; kind < here.size(); ++kind)
			here[kind] = static_cast<INT16>((std::min)(INT32{here[kind]}, INT32{SectorInfo[question.kept].uiNumberOfPrisonersOfWar[kind]}));
	return here;
}

bool PrisonLost(INT16 sector) noexcept { return sector > 0 && StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(sector)].fEnemyControlled; }

// The campaign goes on while the question stands. False when it is settled: the army took
// the prison that keeps them (stock tells the players that it freed them), or nobody is left.
bool SettlePrisonerQuestion(OpenQuestion& question)
{
	const auto here = StillKept(question);
	if (PrisonLost(question.kept) || std::all_of(here.begin(), here.end(), [](INT16 count) { return count <= 0; })) return false;
	for (std::size_t at = question.places.size(); at-- > 0;)
	{
		if (!PrisonLost(question.places[at])) continue;
		question.places.erase(question.places.begin() + static_cast<std::ptrdiff_t>(at));
		question.shown.choices.erase(question.shown.choices.begin() + static_cast<std::ptrdiff_t>(at));
		// Another list, so an answer to the old one no longer counts.
		question.shown.number = NextQuestion();
	}
	return true;
}

// Whether a YES could be carried out now. The militia's trainers go back to work where the
// menu opens. In a battle, or while the squad gives first aid by itself
// (DedicatedCoopSectorAssignRefusal), that question waits, also about another sector: its
// box would stand in the way.
bool CanAnswerNow(const OpenQuestion& question, const CoopBookView& view) noexcept
{
	if (question.about == OpenQuestion::About::Prisoners) return true;
	if (!IsJa2TacticalWorldLoaded()) return view.strategic;
	return view.tactical && view.securedSector && !gTacticalStatus.fAutoBandageMode && !gTacticalStatus.fAutoBandagePending;
}

void SettleQuestions(const CoopBookView& view)
{
	questions.erase(std::remove_if(questions.begin(), questions.end(), [&](OpenQuestion& question) {
		return question.about == OpenQuestion::About::Militia ? CanAnswerNow(question, view) && !WordMilitiaQuestion(question) :
			!SettlePrisonerQuestion(question);
	}), questions.end());
}

bool PlaceInPrison(INT16 sector, const std::array<INT16, PRISONER_MAX>& prisoners)
{
	if (sector <= 0 || sector > 255) return false;
	std::array<INT16, PRISONER_MAX> change = prisoners;
	ChangeNumberOfPrisoners(&SectorInfo[sector], change.data());
	return true;
}

void SendPrisoners(OpenQuestion& question, INT16 place)
{
	// Out of the prison that kept them, as far as they are still there: some may have been
	// questioned, or have got out, in the meantime.
	std::array<INT16, PRISONER_MAX> here = StillKept(question);
	if (question.kept > 0)
	{
		std::array<INT16, PRISONER_MAX> away{};
		for (std::size_t kind = 0; kind < here.size(); ++kind) away[kind] = static_cast<INT16>(-here[kind]);
		(void)PlaceInPrison(question.kept, away);
	}
	SendCapturedEnemies(place, question.x, question.y, here.data());
}

CoopBookAnswer Ok(const wchar_t* text = nullptr, std::uint32_t detail = 0) { return MakeCoopBookAnswer(CoopBookOutcome::Applied, text, detail); }
CoopBookAnswer No(const wchar_t* text = nullptr, std::uint32_t detail = 0) { return MakeCoopBookAnswer(CoopBookOutcome::Refused, text, detail); }

// AssignmentMenuBtnCallback and the menus beside it, for work with no more to it than this.
void ChangeAssignment(TacticalActor& merc, INT8 assignment, bool leavesSquad = true)
{
	merc.assignment().previous() = merc.assignment().current();
	if (merc.assignment().current() != assignment) SetTimeOfAssignmentChangeForMerc(&merc);
	if (merc.assignment().previous() == VEHICLE) (void)TakeSoldierOutOfVehicle(&merc);
	if (leavesSquad) (void)RemoveCharacterFromSquads(&merc);
	ChangeSoldiersAssignment(&merc, assignment);
	if (leavesSquad) (void)AssignMercToAMovementGroup(&merc);
}

// The stats of the nine lines after FAC_PRACTICE_STRENGTH, FAC_STUDENT_ and FAC_TRAINER_STRENGTH.
constexpr INT8 FacilityStats[] = {STRENGTH, DEXTERITY, AGILITY, HEALTH, MARKSMANSHIP, MEDICAL, MECHANICAL, LEADERSHIP, EXPLOSIVE_ASSIGN};
static_assert(FAC_PRACTICE_EXPLOSIVES - FAC_PRACTICE_STRENGTH == 8 && FAC_STUDENT_EXPLOSIVES - FAC_STUDENT_STRENGTH == 8 &&
	FAC_TRAINER_EXPLOSIVES - FAC_TRAINER_STRENGTH == 8 && FAC_PRACTICE_MEDICAL - FAC_PRACTICE_STRENGTH == 5 &&
	FAC_PRACTICE_LEADERSHIP - FAC_PRACTICE_STRENGTH == 7);

// FacilityAssignmentMenuBtnCallback.
CoopBookAnswer WorkAtFacility(TacticalActor& merc, const CoopAssignOrder& order)
{
	const unsigned type = order.a, work = order.b;
	if (!type || type >= NUM_FACILITY_TYPES || work == FAC_AMBIENT || work >= NUM_FACILITY_ASSIGNMENTS)
		return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!FacilityHere(merc, type) || !gFacilityTypes[type].AssignmentData[work].ubStaffLimit) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	if (!BasicCanCharacterFacility(&merc) || (SnitchWork(work) && !CanCharacterSnitch(&merc))) return No();
	const INT32 vehicle = static_cast<INT32>(order.c) - 1;
	if (work == FAC_REPAIR_VEHICLE && (vehicle < 0 || vehicle >= ubNumberOfVehicles || !pVehicleList[vehicle].fValid ||
		!IsThisVehicleAccessibleToSoldier(&merc, vehicle))) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	DedicatedCoopBoxCapture box;
	if (!CanCharacterFacilityWithErrorReport(&merc, static_cast<UINT8>(type), static_cast<UINT8>(work))) return No(box.text().c_str());
	const INT32 perHour = gFacilityTypes[type].AssignmentData[work].sCostPerHour;
	if (perHour > 0)
	{
		if (!IsOutstandingFacilityDebtWithErrorReport())
			return No(box.text().c_str(), (box.flags() & MSG_BOX_FLAG_YESNO) && giTotalOwedForFacilityOperationsToday > 0 ?
				PackCoopAssignAsk(CoopAssignAsk::FacilityDebt, static_cast<std::uint32_t>(giTotalOwedForFacilityOperationsToday)) : 0);
		// Stock assigns the merc and then asks; a NO puts them on a squad. Here the question
		// comes first, so a player who leaves it at that changes nothing.
		if (order.agreed != static_cast<std::uint32_t>(perHour) + 1)
		{
			CHAR16 text[256] = {};
			(void)sgp_swprintf(text, std::size(text), New113HAMMessage[CostPerHourWords], perHour);
			return No(text, PackCoopAssignAsk(CoopAssignAsk::FacilityCost, static_cast<std::uint32_t>(perHour)));
		}
	}

	auto& assignment = merc.assignment();
	assignment.previous() = assignment.current();
	if (assignment.previous() == VEHICLE) (void)TakeSoldierOutOfVehicle(&merc);
	(void)RemoveCharacterFromSquads(&merc);
	const auto train = [&](unsigned first, INT8 how) {
		assignment.trainingStat() = FacilityStats[work - first];
		ChangeSoldiersAssignment(&merc, how);
	};
	if (work >= FAC_PRACTICE_STRENGTH && work <= FAC_PRACTICE_EXPLOSIVES) train(FAC_PRACTICE_STRENGTH, TRAIN_SELF);
	else if (work >= FAC_STUDENT_STRENGTH && work <= FAC_STUDENT_EXPLOSIVES) train(FAC_STUDENT_STRENGTH, TRAIN_BY_OTHER);
	else if (work >= FAC_TRAINER_STRENGTH && work <= FAC_TRAINER_EXPLOSIVES) train(FAC_TRAINER_STRENGTH, TRAIN_TEAMMATE);
	else switch (work)
	{
		case FAC_STAFF: ChangeSoldiersAssignment(&merc, FACILITY_STAFF); break;
		case FAC_FOOD: ChangeSoldiersAssignment(&merc, FACILITY_EAT); break;
		case FAC_REST: ChangeSoldiersAssignment(&merc, FACILITY_REST); break;
		case FAC_REPAIR_ITEMS:
		case FAC_REPAIR_VEHICLE:
		case FAC_REPAIR_ROBOT:
			(void)MakeSureToolKitIsInHand(&merc);
			ChangeSoldiersAssignment(&merc, FACILITY_REPAIR);
			assignment.clearRepairTargets();
			assignment.clearRepairVehicle();
			if (work == FAC_REPAIR_VEHICLE) assignment.repairVehicleId() = static_cast<INT8>(vehicle);
			else if (work == FAC_REPAIR_ROBOT) assignment.setFixingRobot(TRUE);
			break;
		case FAC_DOCTOR:
			(void)MakeSureMedKitIsInHand(&merc);
			ChangeSoldiersAssignment(&merc, FACILITY_DOCTOR);
			break;
		case FAC_PATIENT: ChangeSoldiersAssignment(&merc, FACILITY_PATIENT); break;
		case FAC_INTERROGATE_PRISONERS:
			MakeSoldierKnownAsMercInPrison(&merc, merc.deployment().sectorX(), merc.deployment().sectorY());
			ChangeSoldiersAssignment(&merc, FACILITY_INTERROGATE_PRISONERS);
			break;
		case FAC_PRISON_SNITCH: ChangeSoldiersAssignment(&merc, FACILITY_PRISON_SNITCH); break;
		case FAC_SPREAD_PROPAGANDA: ChangeSoldiersAssignment(&merc, FACILITY_SPREAD_PROPAGANDA); break;
		case FAC_SPREAD_PROPAGANDA_GLOBAL: ChangeSoldiersAssignment(&merc, FACILITY_SPREAD_PROPAGANDA_GLOBAL); break;
		case FAC_GATHER_RUMOURS: ChangeSoldiersAssignment(&merc, FACILITY_GATHER_RUMOURS); break;
		case FAC_STRATEGIC_MILITIA_MOVEMENT: ChangeSoldiersAssignment(&merc, FACILITY_STRATEGIC_MILITIA_MOVEMENT); break;
	}
	(void)AssignMercToAMovementGroup(&merc);
	assignment.facilityType() = static_cast<INT16>(type);
	return Ok(nullptr, work == FAC_INTERROGATE_PRISONERS ? PackCoopAssignAsk(CoopAssignAsk::Prisoners) : 0);
}

// Doctor and patient: the plain order, and stock's question about surgery in its answer.
CoopBookAnswer HealOrLieDown(TacticalActor& merc, bool patient)
{
	using Code = DedicatedCoopAssignmentCode;
	const Code code = ApplyDedicatedCoopAssignment(GetJa2TacticalEntityId(merc),
		static_cast<std::uint8_t>(patient ? DedicatedCoopAssignmentKind::Patient : DedicatedCoopAssignmentKind::Doctor), 0,
		IsJa2TacticalWorldLoaded() && merc.roster().inSector());
	if (code == Code::WorldLoaded) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	if (code != Code::Applied && code != Code::Unchanged) return No();
	DedicatedCoopBoxCapture box;
	AskAboutSurgery(&merc, patient);
	if (!box.asked()) return Ok();
	if (!(box.flags() & MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS)) return Ok(box.text().c_str(), PackCoopAssignAsk(CoopAssignAsk::Surgery));
	std::wstring words = box.text();
	for (unsigned button = 0; button < 4; ++button)
	{
		words.push_back(CoopAssignButtonMark);
		words += gzUserDefinedButton[button];
	}
	return Ok(words.c_str(), PackCoopAssignAsk(CoopAssignAsk::SurgeryBloodBag));
}

CoopBookAnswer Operate(TacticalActor& merc, bool patient, bool bloodBag)
{
	DedicatedCoopBoxCapture box;
	// Who can be operated on, and by whom, is worked out again: time has passed since.
	AskAboutSurgery(&merc, patient);
	if (!box.asked() || (bloodBag && !(box.flags() & MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS))) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	box.clear();
	// Stock's first button is the one with the blood bag; YES has the number of the second.
	AnswerAboutSurgery(bloodBag ? UINT8{1} : static_cast<UINT8>(MSG_BOX_RETURN_YES), patient);
	return Ok(box.text().c_str());
}

CoopBookAnswer CarryOut(TacticalActor& merc, const CoopAssignOrder& order)
{
	const auto set = [&](INT8 assignment, INT32 a = 0, INT32 b = 0, INT32 c = 0) {
		SetSoldierAssignment(&merc, assignment, a, b, c);
		return merc.assignment().current() == assignment ? Ok() : No();
	};
	auto& flags = merc.featureFlags().secondaryFlags();
	const INT16 x = merc.deployment().sectorX(), y = merc.deployment().sectorY();
	const INT8 z = merc.deployment().sectorZ();
	const bool stat = order.a < NUM_TRAINABLE_STATS;
	switch (order.work)
	{
		case Work::Doctor: return HealOrLieDown(merc, false);
		case Work::Patient: return HealOrLieDown(merc, true);
		case Work::RepairItems:
			return CanCharacterRepair(&merc) && DoesCharacterHaveAnyItemsToRepairInAnyPass(&merc) ? set(REPAIR, FALSE, FALSE, -1) : No();
		case Work::RepairVehicle:
			return z == 0 && CanCharacterRepair(&merc) && RepairsVehicles(merc, order.a) && CanCharacterRepairVehicle(&merc, order.a) &&
				FindToolkit(&merc) != NO_SLOT ? set(REPAIR, FALSE, FALSE, order.a) : No();
		case Work::RepairSam:
			return z == 0 && CanCharacterRepair(&merc) && IsThisSectorASAMSector(x, y, z) && IsTheSAMSiteInSectorRepairable(x, y, z) &&
				CanSoldierRepairSAM(&merc) && FindToolkit(&merc) != NO_SLOT ? set(REPAIR, TRUE, FALSE, -1) : No();
		case Work::RepairRobot:
			return z == 0 && CanCharacterRepair(&merc) && IsRobotInThisSector(x, y, z) && CanCharacterRepairRobot(&merc) &&
				FindToolkit(&merc) != NO_SLOT ? set(REPAIR, FALSE, TRUE, -1) : No();
		case Work::TrainSelf:
			if (!stat) break;
			return CanCharacterTrainStat(&merc, static_cast<INT8>(order.a), TRUE, FALSE) ? set(TRAIN_SELF, order.a) : No();
		case Work::TrainWorkers:
			if (!CanCharacterTrainWorkers(&merc)) return No();
			// Not SetSoldierAssignment: for workers that opens the militia's question of the price.
			ChangeAssignment(merc, TRAIN_WORKERS);
			return Ok();
		case Work::TrainTeammate:
			if (!stat) break;
			return CanCharacterTrainTeammates(&merc) && CanCharacterTrainStat(&merc, static_cast<INT8>(order.a), FALSE, TRUE) ?
				set(TRAIN_TEAMMATE, order.a) : No();
		case Work::TrainByOther:
			if (!stat) break;
			return CanCharacterBeTrainedByOther(&merc) && CanCharacterTrainStat(&merc, static_cast<INT8>(order.a), TRUE, FALSE) ?
				set(TRAIN_BY_OTHER, order.a) : No();
		case Work::RadioScan:
			return BasicCanCharacterAssignment(&merc, TRUE) && TacticalActorRadio::canUse(merc) ? set(RADIO_SCAN) : No();
		case Work::SnitchOn:
		case Work::SnitchOff:
		case Work::SnitchCalmOn:
		case Work::SnitchCalmOff:
		{
			if (!CanCharacterSnitch(&merc)) return No();
			const auto flag = order.work == Work::SnitchOn || order.work == Work::SnitchOff ?
				SOLDIER_SNITCHING_OFF : SOLDIER_PREVENT_MISBEHAVIOUR_OFF;
			if (order.work == Work::SnitchOff || order.work == Work::SnitchCalmOff) flags |= flag;
			else flags &= ~flag;
			return Ok();
		}
		case Work::Propaganda: return CanCharacterSpreadPropaganda(&merc) ? set(SNITCH_SPREAD_PROPAGANDA) : No();
		case Work::Rumours: return CanCharacterGatherInformation(&merc) ? set(SNITCH_GATHER_RUMOURS) : No();
		case Work::SpyConceal:
		case Work::SpyIntel:
			// Only somebody under cover already: they keep their group and stay in hiding.
			if (!CanCharacterSpyAssignment(&merc)) return No();
			ChangeAssignment(merc, order.work == Work::SpyIntel ? GATHERINTEL : CONCEALED, false);
			return Ok();
		case Work::MoveItems:
		{
			std::vector<std::uint8_t> sectors;
			if (z != 0 || !CanCharacterPractise(&merc) || !MoveItemsFrom(merc, sectors)) return No();
			if (order.b > 1 || (order.b && !gGameExternalOptions.fMilitiaUseSectorInventory)) break;
			if (std::find(sectors.begin(), sectors.end(), order.a) == sectors.end()) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
			const CoopBookAnswer answer = set(MOVE_EQUIPMENT, order.a);
			if (answer.outcome != CoopBookOutcome::Applied) return answer;
			if (order.b) merc.featureFlags().primaryFlags() |= SOLDIER_MOVEITEM_RESTRICTED;
			else merc.featureFlags().primaryFlags() &= ~SOLDIER_MOVEITEM_RESTRICTED;
			return answer;
		}
		case Work::Fortify: return CanCharacterFortify(&merc) ? set(FORTIFICATION) : No();
		case Work::Administration: return CanCharacterAdministration(&merc) ? set(ADMINISTRATION) : No();
		case Work::Exploration: return CanCharacterExplore(&merc) ? set(EXPLORATION) : No();
		case Work::Diagnose:
		case Work::TreatSector:
		case Work::Bury:
			// DiseaseMenuBtnCallback asks no more than that the box could open.
			if (!CanCharacterDiagnoseDisease(&merc)) return No();
			ChangeAssignment(merc, order.work == Work::Diagnose ? DISEASE_DIAGNOSE :
				order.work == Work::TreatSector ? DISEASE_DOCTOR_SECTOR : BURIAL);
			return Ok();
		case Work::Facility: return WorkAtFacility(merc, order);
		case Work::Interrogate:
			if (order.a >= std::size(InterrogationFlags)) break;
			if (merc.assignment().current() != FACILITY_INTERROGATE_PRISONERS) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
			flags &= ~SOLDIER_INTERROGATE_ALL;
			flags |= InterrogationFlags[order.a];
			return Ok();
		case Work::PayFacilityDebt:
			if (giTotalOwedForFacilityOperationsToday <= 0) return Ok();
			// Never more than the player said yes to, nor more than there is.
			if (order.agreed != static_cast<std::uint32_t>(giTotalOwedForFacilityOperationsToday) + 1 ||
				LaptopSaveInfo.iCurrentBalance < giTotalOwedForFacilityOperationsToday) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
			HandleManualPaymentFacilityDebt();
			return Ok();
		case Work::Operate:
			if (order.a > 1 || order.b > 1) break;
			return Operate(merc, order.a != 0, order.b != 0);
		case Work::BoardVehicle:
		{
			const CoopVehicleRefusal refusal = BoardDedicatedCoopVehicle(GetJa2TacticalEntityId(merc), order.a);
			if (refusal == CoopVehicleRefusal::None) return Ok();
			const std::uint32_t detail = PackCoopAssignAsk(CoopAssignAsk::None, static_cast<std::uint32_t>(refusal));
			if (refusal != CoopVehicleRefusal::Full) return No(DedicatedCoopVehicleWords(refusal), detail);
			CHAR16 text[256] = {};
			(void)sgp_swprintf(text, std::size(text), gzLateLocalizedString[VehicleFullWords],
				gNewVehicle[pVehicleList[order.a].ubVehicleType].NewVehicleStrings);
			return No(text, detail);
		}
		case Work::None: break;
	}
	return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
}
}

DedicatedCoopBoxCapture::DedicatedCoopBoxCapture() noexcept : outer_(boxCapture) { boxCapture = this; }
DedicatedCoopBoxCapture::~DedicatedCoopBoxCapture() { boxCapture = outer_; }

bool CaptureDedicatedCoopBox(const CHAR16* text, UINT32 flags)
{
	if (!boxCapture) return false;
	boxCapture->asked_ = true;
	boxCapture->flags_ = flags;
	boxCapture->text_ = Words(text);
	return true;
}

void KeepDedicatedCoopCharactersList()
{
	std::vector<SoldierID> mercs;
	ForEachMerc([&](const TacticalActor& merc) { mercs.push_back(merc.identity().id()); });
	const std::size_t slots = giMAXIMUM_NUMBER_OF_PLAYER_SLOTS;
	if (mercs.size() > slots) mercs.resize(slots);
	std::size_t listed = 0;
	bool same = true;
	while (listed < slots && gCharactersList[listed].fValid)
	{
		same = same && std::find(mercs.begin(), mercs.end(), gCharactersList[listed].usSolID) != mercs.end();
		++listed;
	}
	if (same && listed == mercs.size()) return;
	// Only the list: ReBuildCharactersList also selects somebody on a screen nobody sees.
	for (std::size_t slot = 0; slot < slots; ++slot)
	{
		gCharactersList[slot].fValid = slot < mercs.size();
		gCharactersList[slot].usSolID = slot < mercs.size() ? mercs[slot] : SoldierID(NOBODY);
	}
}

bool AskDedicatedCoopPrisonersWhereTo(const CHAR16* text, const std::vector<std::pair<INT16, STR16>>& places,
	const INT16 prisoners[], INT16 sectorX, INT16 sectorY)
{
	if (!IsDedicatedCoopProcess()) return false;
	OpenQuestion question;
	question.about = OpenQuestion::About::Prisoners;
	question.x = sectorX;
	question.y = sectorY;
	std::copy(prisoners, prisoners + PRISONER_MAX, question.prisoners.begin());
	question.shown.text = Words(text);
	for (const auto& [sector, name] : places)
	{
		// Stock's last entry, the questioning on the spot, always has a place.
		if (question.places.size() + 1 >= MaximumCoopAssignChoices && &sector != &places.back().first) continue;
		question.places.push_back(sector);
		question.shown.choices.push_back(Words(name));
	}
	if (question.places.empty()) return false;
	if (question.places.size() < 2 || questions.size() >= MaximumCoopAssignQuestions)
	{
		SendPrisoners(question, question.places.front());
		return true;
	}
	if (PlaceInPrison(question.places.front(), question.prisoners)) question.kept = question.places.front();
	question.shown.number = NextQuestion();
	questions.push_back(std::move(question));
	return true;
}

void AskDedicatedCoopNextMilitiaTraining(INT16 sectorX, INT16 sectorY)
{
	if (questions.size() >= MaximumCoopAssignQuestions) return;
	OpenQuestion question;
	question.about = OpenQuestion::About::Militia;
	question.x = sectorX;
	question.y = sectorY;
	ForEachMerc([&](TacticalActor& merc) {
		if (merc.assignment().current() == TRAIN_TOWN && SameSector(merc, sectorX, sectorY, 0) && !merc.deployment().isBetweenSectors())
			question.trainers.push_back(GetJa2TacticalEntityId(merc));
	});
	// The words follow where it can be answered (WordMilitiaQuestion), when the price can be told.
	if (!question.trainers.empty()) questions.push_back(std::move(question));
}

void CaptureDedicatedCoopAssignQuestions(DedicatedCoopQuestionSaveState& output)
{
	for (const OpenQuestion& question : questions)
	{
		if (question.about == OpenQuestion::About::Militia)
		{
			DedicatedCoopSavedTraining saved;
			saved.x = static_cast<std::uint8_t>(question.x);
			saved.y = static_cast<std::uint8_t>(question.y);
			for (const TacticalEntityId& trainer : question.trainers)
			{
				std::uint16_t profile = 0;
				if (DedicatedCoopProfileOfMerc(trainer, profile)) saved.trainers.push_back(profile);
			}
			if (!saved.trainers.empty()) output.trainings.push_back(std::move(saved));
			continue;
		}
		DedicatedCoopSavedPrisoners saved;
		saved.x = static_cast<std::uint8_t>(question.x);
		saved.y = static_cast<std::uint8_t>(question.y);
		saved.kept = question.kept;
		for (const INT16 count : question.prisoners)
			saved.prisoners.push_back(static_cast<std::uint16_t>((std::max)(count, INT16{0})));
		saved.text = question.shown.text;
		for (std::size_t i = 0; i < question.places.size() && i < question.shown.choices.size(); ++i)
			saved.places.push_back({question.places[i], question.shown.choices[i]});
		output.prisoners.push_back(std::move(saved));
	}
}

void RestoreDedicatedCoopAssignQuestions(const DedicatedCoopQuestionSaveState& saved)
{
	for (const DedicatedCoopSavedPrisoners& row : saved.prisoners)
	{
		// Another build with other kinds of prisoners: they stay in the prison that has them.
		if (questions.size() >= MaximumCoopAssignQuestions || row.prisoners.size() != PRISONER_MAX) continue;
		OpenQuestion question;
		question.about = OpenQuestion::About::Prisoners;
		question.x = row.x;
		question.y = row.y;
		question.kept = row.kept;
		std::copy(row.prisoners.begin(), row.prisoners.end(), question.prisoners.begin());
		question.shown.text = row.text;
		for (const DedicatedCoopSavedPrisonerPlace& place : row.places)
		{
			question.places.push_back(place.place);
			question.shown.choices.push_back(place.name);
		}
		question.shown.number = NextQuestion();
		questions.push_back(std::move(question));
	}
	for (const DedicatedCoopSavedTraining& row : saved.trainings)
	{
		OpenQuestion question;
		question.about = OpenQuestion::About::Militia;
		question.x = row.x;
		question.y = row.y;
		for (const std::uint16_t profile : row.trainers)
		{
			const TacticalEntityId trainer = DedicatedCoopMercOfProfile(profile);
			if (trainer.valid()) question.trainers.push_back(trainer);
		}
		if (!question.trainers.empty() && questions.size() < MaximumCoopAssignQuestions) questions.push_back(std::move(question));
	}
}

void ForgetDedicatedCoopAssignQuestions() noexcept { questions.clear(); }

void WriteDedicatedCoopAssignments(const CoopBookView& view, CoopBookPublisher& book)
{
	KeepDedicatedCoopCharactersList();
	SettleQuestions(view);
	std::vector<CoopAssignQuestion> asked;
	for (const OpenQuestion& question : questions)
		if (question.shown.number && CanAnswerNow(question, view)) asked.push_back(question.shown);
	CoopBookWriter page;
	if (!asked.empty()) WriteCoopAssignQuestions(page, asked);
	(void)book.write(CoopBookChapter::Assignments, CoopAssignQuestionPage, page.bytes());
	// Stock's menu of the map, which shows over a loaded sector too, and beside a merc in it.
	std::size_t number = CoopAssignFirstMenuPage;
	if (view.map())
	{
		menus.refresh(view);
		for (const MenuShelf::Entry& entry : menus.entries)
			(void)book.write(CoopBookChapter::Assignments, static_cast<std::uint8_t>(number++), entry.bytes);
	}
	book.truncate(CoopBookChapter::Assignments, static_cast<std::uint8_t>(number));
}

CoopBookAnswer RunDedicatedCoopAssignOrder(const CoopBookView& view, const CoopBookOrder& bytes)
{
	try
	{
		CoopAssignOrder order;
		if (!ReadCoopAssignOrder(bytes.bytes, order)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		if (!view.map()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		TacticalActor* const merc = ResolveJa2TacticalEntity(order.merc);
		if (!merc || !MayWork(*merc) ||
			!SameSector(*merc, order.x, order.y, static_cast<INT8>(order.z))) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		const bool here = DedicatedCoopMapMercNow(view, *merc) != DedicatedCoopMapMerc::Elsewhere;
		CoopBookAnswer refusal;
		if (here && !MayAssignInDedicatedCoopSector(view, *merc, 0, refusal)) return refusal;
		if (here && DedicatedCoopSectorExitBusy()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		// Stock lets an unconscious merc only become a patient.
		if (merc->vitals().health() < OKLIFE && order.work != Work::Patient &&
			!(order.work == Work::Operate && order.a == 1)) return No();
		KeepDedicatedCoopCharactersList();
		const INT16 x = merc->deployment().sectorX(), y = merc->deployment().sectorY();
		const INT8 before = merc->assignment().current();
		CoopBookAnswer answer = CarryOut(*merc, order);
		if (answer.outcome == CoopBookOutcome::Applied)
		{
			if (here && merc->assignment().current() != before) ShowDedicatedCoopSectorAssignment(*merc);
			// The map screen loop would re-evaluate idle mercs; the server has none.
			ReEvaluateEveryonesNothingToDo();
			menus.refreshSector(x, y, view);
			std::printf("[dedicated] assignment order %u (%u,%u,%u): %ls now has assignment %d\n", static_cast<unsigned>(order.work),
				order.a, order.b, order.c, merc->GetName(), static_cast<int>(merc->assignment().current()));
			std::fflush(stdout);
		}
		return answer;
	}
	catch (...)
	{
		return MakeCoopBookAnswer(CoopBookOutcome::Refused);
	}
}

CoopBookAnswer RunDedicatedCoopAssignReply(const CoopBookView& view, const CoopBookOrder& bytes)
{
	try
	{
		CoopAssignReply reply;
		if (!ReadCoopAssignReply(bytes.bytes, reply)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		const auto found = std::find_if(questions.begin(), questions.end(),
			[&](const OpenQuestion& question) { return question.shown.number == reply.question; });
		// The other player was first.
		if (found == questions.end()) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		if (found->about == OpenQuestion::About::Prisoners)
		{
			if (reply.choice >= found->places.size()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
			OpenQuestion question = std::move(*found);
			questions.erase(found);
			SendPrisoners(question, question.places[reply.choice]);
			return Ok();
		}
		if (reply.choice > 1) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		// A NO changes nothing and is good at any time.
		if (reply.choice && (!CanAnswerNow(*found, view) || DedicatedCoopSectorExitBusy())) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		const OpenQuestion question = std::move(*found);
		questions.erase(found);
		if (!reply.choice) return Ok();
		unsigned back = 0;
		DedicatedCoopAssignmentCode last = DedicatedCoopAssignmentCode::Applied;
		for (const TacticalEntityId& id : question.trainers)
		{
			TacticalActor* const merc = ResolveJa2TacticalEntity(id);
			if (!merc || !MayWork(*merc) || !SameSector(*merc, question.x, question.y, 0)) continue;
			// Never at another price than the one agreed to.
			const INT32 cost = DedicatedCoopMilitiaTrainingCost(merc);
			if (cost > 0 && cost != question.cost) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
			const bool here = IsJa2TacticalWorldLoaded() && merc->roster().inSector();
			last = ApplyDedicatedCoopAssignment(id, static_cast<std::uint8_t>(DedicatedCoopAssignmentKind::TrainMilitia), 1, here);
			if (here && last == DedicatedCoopAssignmentCode::Applied) ShowDedicatedCoopSectorAssignment(*merc);
			back += last == DedicatedCoopAssignmentCode::Applied || last == DedicatedCoopAssignmentCode::Unchanged;
		}
		if (back) return Ok();
		if (last == DedicatedCoopAssignmentCode::InsufficientFunds)
		{
			CHAR16 text[256] = {};
			(void)sgp_swprintf(text, std::size(text), pMilitiaConfirmStrings[8], question.cost);
			return No(text);
		}
		return No();
	}
	catch (...)
	{
		return MakeCoopBookAnswer(CoopBookOutcome::Refused);
	}
}
