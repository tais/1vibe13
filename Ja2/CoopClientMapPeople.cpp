#include "CoopClientMapPeople.h"

#include "CampaignClockAdapter.h"
#include "CoopClientBook.h"
#include "CoopClientMapCharacter.h"
#include "CoopClientMapInventory.h"
#include "CoopClientMercRecords.h"
#include "CoopClientStockPanels.h"

#include "Animation Data.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface.h"
#include "MapCharacterHost.h"
#include "mapscreen.h"
#include "Overhead Types.h"
#include "Overhead.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "Vehicles.h"

#include <algorithm>
#include <array>
#include <cwchar>
#include <memory>
#include <utility>
#include <vector>

// Stock keeps these to its own files.
extern BOOLEAN fSelectedListOfMercsForMapScreen[CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS];
extern void initMapViewAndBorderCoordinates(void);

using CoopSession::CoopBookChapter;
using CoopSession::CoopCampaignTeam;
using CoopSession::CoopCampaignTeamMember;
using CoopSession::CoopMapCharacter;
using CoopSession::CoopMapRepair;
using CoopSession::CoopMercSheet;

namespace
{
constexpr std::size_t MostRows = CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS;
// Stock's panel takes the row in a signed byte.
constexpr std::int32_t LastPanelRow = 127;
// Every number a page can name is a place in this list, so no wrong one leaves it.
constexpr std::size_t VehiclePlaces = 256;
constexpr UINT8 VehiclesTold = 255;
constexpr std::size_t FirstRepaired = 100;

// The map's own soldiers over a loaded sector.
struct OwnSoldiers
{
	OwnSoldiers() : repository(records.data(), slots.data(), records.size()) { repository.initializeSlots(); }
	std::array<TacticalActor, TOTAL_SOLDIERS> records;
	std::array<TacticalActor*, TOTAL_SOLDIERS> slots{};
	Ja2SoldierRepository repository;
};

struct People
{
	bool shown = false;
	bool laidOut = false;
	// Where the soldiers are: in the places they found (a sector's world brings its own),
	// or in `own`.
	Ja2SoldierRepository* repository = nullptr;
	std::unique_ptr<OwnSoldiers> own;
	// How many stages stand, whether the own soldiers are on it, and whose places it took.
	unsigned stages = 0;
	bool onStage = false;
	Ja2SoldierRepository* sector = nullptr;
	std::unique_ptr<CoopCampaignTeam> team;
	std::vector<TacticalEntityId> placed;
	std::vector<TacticalEntityId> rows;
	std::vector<bool> chosen;
	std::int32_t row = -1;
	std::uint64_t teamRevision = 0, teamSession = 0, sheets = 0, characters = 0, rules = 0;
	std::uint32_t minute = 0;
	std::vector<CoopMapCharacter> more;
	// Several hundred kilobytes: only while the map shows.
	std::unique_ptr<std::array<VEHICLETYPE, VehiclePlaces>> vehicles;
	std::vector<std::uint8_t> repaired;
	// What is put back at the end.
	CampaignClockSession::Snapshot clock{};
	VEHICLETYPE* vehicleList = nullptr;
	UINT8 vehicleCount = 0;
	INT16 selected = -1;
};

People& Map()
{
	static People* const people = new People;
	return *people;
}

const CoopMapCharacter* More(const People& people, TacticalEntityId merc) noexcept
{
	for (const CoopMapCharacter& row : people.more)
		if (row.merc == merc) return &row;
	return nullptr;
}

TacticalActor* SoldierOf(TacticalEntityId merc) noexcept
{
	Ja2SoldierRepository* const repository = Map().repository;
	if (!repository || !merc.valid() || merc.slot >= repository->capacity()) return nullptr;
	TacticalActor* const soldier = repository->resolve(merc.slot);
	return soldier && soldier->roster().active() && soldier->identity().incarnation() == merc.incarnation ? soldier : nullptr;
}

bool TakeRules(People& people)
{
	const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::CampaignRules);
	if (changes == people.rules) return false;
	people.rules = changes;
	const CoopSession::CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::CampaignRules);
	CoopSession::CoopCampaignRules rules;
	if (!page || !ReadCoopCampaignRules(page->bytes, rules) || !ApplyCoopCampaignRules(rules)) return false;
	CoopClientStockPanelsLayOutAgain();
	return true;
}

// Where things are in stock's character panel depends on the inventory (Game Init.cpp).
void LayOut()
{
	initMapViewAndBorderCoordinates();
	if (UsingNewInventorySystem()) InitializeInvPanelCoordsNew();
	else InitializeInvPanelCoordsOld();
}

bool TakeCharacters(People& people, const std::vector<CoopMapCharacter>* given)
{
	if (given)
	{
		people.more = *given;
		return true;
	}
	const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::MapCharacter);
	if (changes == people.characters) return false;
	people.characters = changes;
	const CoopSession::CoopBookPage* const page =
		CoopClientBookPage(CoopBookChapter::MapCharacter, CoopSession::CoopMapCharacterPage);
	// A page this client cannot read, or a broken line, leaves what was known.
	return page && ReadCoopMapCharacters(page->bytes, people.more);
}

void Vehicle(People& people, std::uint8_t number, std::uint8_t type, const CoopCampaignTeamMember& member)
{
	VEHICLETYPE& vehicle = (*people.vehicles)[number - 1];
	vehicle.ubVehicleType = type < NUM_PROFILES ? type : 0;
	vehicle.sSectorX = member.x;
	vehicle.sSectorY = member.y;
	vehicle.sSectorZ = member.z;
	vehicle.fBetweenSectors = member.betweenSectors ? TRUE : FALSE;
	vehicle.ubProfileID = static_cast<UINT8>(member.profile);
}

// What the team list says.
void PutMember(const CoopCampaignTeamMember& member, TacticalActor& soldier) noexcept
{
	soldier.initialize();
	auto& identity = soldier.identity();
	identity.id() = SoldierID{member.actor.slot};
	identity.incarnation() = member.actor.incarnation;
	identity.profile() = static_cast<UINT8>(member.profile);
	soldier.roster().active() = TRUE;
	soldier.roster().inSector() = FALSE;
	soldier.roster().team() = OUR_TEAM;
	soldier.vitals().health() = static_cast<INT8>(member.life);
	soldier.vitals().maximumHealth() = static_cast<INT8>(member.lifeMax);
	soldier.vitals().breath() = static_cast<INT8>(member.breath);
	soldier.vitals().maximumBreath() = 100;
	if (member.life == 0) soldier.status().set(SOLDIER_DEAD);
	soldier.assignment().reset();
	soldier.assignment().clearFacility();
	soldier.assignment().clearRepairVehicle();
	soldier.position().gridNo() = NOWHERE;
}

// What the sheet leaves to others, over it: the list on the map, and its page.
void PutRest(People& people, const CoopCampaignTeamMember& member, TacticalActor& soldier)
{
	auto& deployment = soldier.deployment();
	deployment.sectorX() = member.x;
	deployment.sectorY() = member.y;
	deployment.sectorZ() = SPY_LOCATION(member.assignment) ? member.z : (std::min<UINT8>)(member.z, 3);
	deployment.betweenSectors() = member.betweenSectors ? TRUE : FALSE;
	deployment.groupId() = 0;
	deployment.vehicleId() = member.vehicle ? member.vehicle - 1 : VehiclesTold;
	if (member.vehicle) Vehicle(people, member.vehicle, member.vehicleType, member);
	auto& assignment = soldier.assignment();
	assignment.current() = member.assignment >= 0 && member.assignment < NUM_ASSIGNMENTS ? member.assignment
		: static_cast<INT8>(ASSIGNMENT_EMPTY);
	if (member.asleep) assignment.fallAsleep(); else assignment.wakeUp();
	assignment.setAssignmentCompleteAndIdle(member.assignmentDone);
	if (member.powLocationKnown) soldier.featureFlags().secondaryFlags() |= SOLDIER_MERC_POW_LOCATIONKNOWN;
	auto& employment = soldier.employment();
	employment.endTime() = member.contractEnd;
	employment.totalLength() = member.contractDays;
	if (member.epc) employment.mercenaryType() = MERC_TYPE__EPC;
	if (member.aimMerc) employment.mercenaryType() = MERC_TYPE__AIM_MERC;
	if (member.vehicleActor)
	{
		employment.mercenaryType() = MERC_TYPE__VEHICLE;
		soldier.status().set(SOLDIER_VEHICLE);
		soldier.vehicleState().tacticalVehicleId() = 0;
	}

	const CoopMapCharacter* const more = More(people, member.actor);
	MERCPROFILESTRUCT* const profile = member.profile < NUM_PROFILES ? &gMercProfiles[member.profile] : nullptr;
	if (profile && member.vehicleActor) profile->Type = PROFILETYPE_VEHICLE;
	if (!more) return;
	if (more->body < TOTALBODYTYPES)
	{
		soldier.identity().bodyType() = more->body;
		if (profile) profile->ubBodyType = more->body;
	}
	if (member.vehicleActor && more->vehicle)
	{
		soldier.vehicleState().tacticalVehicleId() = static_cast<INT8>((std::min)(more->vehicle - 1, 127));
		Vehicle(people, more->vehicle, more->vehicleType, member);
	}
	assignment.facilityType() = more->facility < MAX_NUM_FACILITY_TYPES ? more->facility : INT16{-1};
	assignment.trainingStat() = static_cast<INT8>(more->trainingStat);
	assignment.setFixingRobot(more->repair == CoopMapRepair::Robot ? TRUE : FALSE);
	assignment.setFixingSamSite(more->repair == CoopMapRepair::SamSite ? TRUE : FALSE);
	if (more->repair == CoopMapRepair::Vehicle)
	{
		// The panel wants the name of its kind only: a place of its own, behind all the real ones.
		auto& repaired = people.repaired;
		std::size_t at = static_cast<std::size_t>(std::find(repaired.begin(), repaired.end(), more->repairVehicle) - repaired.begin());
		if (at == repaired.size()) repaired.push_back(more->repairVehicle);
		at = (std::min<std::size_t>)(at, 127 - FirstRepaired) + FirstRepaired;
		assignment.repairVehicleId() = static_cast<INT8>(at);
		(*people.vehicles)[at].ubVehicleType = more->repairVehicle < NUM_PROFILES ? more->repairVehicle : 0;
	}
	deployment.arrivalTime() = more->arrival;
	employment.startTime() = more->startDay;
	employment.lastContractType() = static_cast<INT8>(more->lastContract);
	employment.lifeInsurance() = more->insured ? 1 : 0;
	if (!more->deposit) employment.medicalDeposit() = 0;
	else if (!employment.medicalDeposit()) employment.medicalDeposit() = 1;
	if (!profile) return;
	profile->sSalary = more->salary[0];
	profile->uiWeeklySalary = more->salary[1];
	profile->uiBiWeeklySalary = more->salary[2];
	profile->sMedicalDepositAmount = more->depositSum;
	profile->iMercMercContractLength = more->unpaidDays;
}

UINT32 ArrivalOf(const TacticalActor& soldier)
{
	const CoopMapCharacter* const more =
		CoopClientMapCharacterOf({static_cast<std::uint16_t>(soldier.identity().id()), soldier.identity().incarnation()});
	return more ? more->arrival : 0;
}

void TakeAway(People& people) noexcept
{
	// The things and the faces go back to the records before the soldiers do.
	GetCoopClientMercRecords().undress();
	for (const TacticalEntityId merc : people.placed)
		if (TacticalActor* const soldier = SoldierOf(merc))
		{
			soldier->initialize();
			soldier->identity().incarnation() = 0;
			soldier->roster().active() = FALSE;
		}
	people.placed.clear();
}

// What the mercs carry and their sheets, and over those what the list and the page say.
void Dress(People& people)
{
	GetCoopClientMercRecords().dress();
	if (!people.team) return;
	const CoopCampaignTeam& team = *people.team;
	for (std::size_t index = 0; index < team.memberCount && index < team.members.size(); ++index)
		if (TacticalActor* const soldier = SoldierOf(team.members[index].actor))
		{
			const CoopCampaignTeamMember& member = team.members[index];
			if (const CoopMercSheet* const sheet = CoopClientMercSheet(member.actor))
			{
				for (std::size_t at = 0; at + 1 < std::size(soldier->identity().name()); ++at)
					soldier->identity().name()[at] = at < sheet->name.size() ? static_cast<CHAR16>(sheet->name[at]) : CHAR16{0};
				// The five numbers of one bar belong to one moment.
				soldier->vitals().health() = static_cast<INT8>(sheet->life);
				soldier->vitals().maximumHealth() = static_cast<INT8>(sheet->lifeMax);
				soldier->vitals().breath() = static_cast<INT8>(sheet->breath);
				soldier->vitals().maximumBreath() = static_cast<INT8>(sheet->breathMax);
			}
			PutRest(people, member, *soldier);
		}
}

void TakeVehicles(People& people) noexcept
{
	people.vehicleList = std::exchange(pVehicleList, people.vehicles->data());
	people.vehicleCount = std::exchange(ubNumberOfVehicles, VehiclesTold);
}

void PutVehiclesBack(People& people) noexcept
{
	pVehicleList = people.vehicleList;
	ubNumberOfVehicles = people.vehicleCount;
}

// The sector's soldiers give stock's places to the map's own, and what the mercs carry, for
// there is one of each thing; and get both back.
void Enter(People& people) noexcept
{
	if (!people.shown || !people.own || people.onStage) return;
	GetCoopClientMercRecords().undress();
	people.sector = &GetJa2SoldierRepository();
	BindJa2SoldierRepository(people.own->repository);
	TakeVehicles(people);
	people.onStage = true;
	try { Dress(people); }
	catch (...) {}
}

void Leave(People& people) noexcept
{
	if (!people.onStage) return;
	people.onStage = false;
	GetCoopClientMercRecords().undress();
	PutVehiclesBack(people);
	BindJa2SoldierRepository(*people.sector);
	people.sector = nullptr;
	GetCoopClientMercRecords().dress();
}

void PutTeam(People& people)
{
	TakeAway(people);
	const CoopCampaignTeam& team = *people.team;
	Ja2SoldierRepository& repository = *people.repository;
	for (VEHICLETYPE& vehicle : *people.vehicles)
	{
		vehicle = VEHICLETYPE{};
		vehicle.fValid = TRUE;
	}
	people.repaired.clear();
	people.placed.reserve(team.memberCount);
	for (std::size_t index = 0; index < team.memberCount && index < team.members.size(); ++index)
	{
		const CoopCampaignTeamMember& member = team.members[index];
		TacticalActor* const soldier = member.actor.slot < repository.capacity() ? repository.resolve(member.actor.slot) : nullptr;
		if (!soldier) continue;
		PutMember(member, *soldier);
		people.placed.push_back(member.actor);
	}
	Dress(people);
}

bool StillThere(const People& people) noexcept
{
	return std::all_of(people.placed.begin(), people.placed.end(), [](TacticalEntityId merc) { return SoldierOf(merc) != nullptr; });
}

// Stock's list, row by row as this player sorted it, and who is selected in it.
bool PutList(People& people, const FullEngineCoopClientMapTeam& list)
{
	std::vector<TacticalEntityId> rows;
	std::vector<bool> chosen;
	std::int32_t row = -1;
	for (std::size_t at = 0; at < list.count() && rows.size() < MostRows; ++at)
	{
		const TacticalEntityId merc = list.actor(at);
		if (!SoldierOf(merc)) continue;
		if (merc == list.selected()) row = static_cast<std::int32_t>(rows.size());
		rows.push_back(merc);
		chosen.push_back(list.chosen(merc));
	}
	if (row > LastPanelRow)
	{
		std::swap(rows[0], rows[static_cast<std::size_t>(row)]);
		const bool first = chosen[0];
		chosen[0] = chosen[static_cast<std::size_t>(row)];
		chosen[static_cast<std::size_t>(row)] = first;
		row = 0;
	}
	if (rows == people.rows && chosen == people.chosen && row == people.row && bSelectedInfoChar == row) return false;
	for (std::size_t at = 0; at < MostRows; ++at)
	{
		const bool valid = at < rows.size();
		gCharactersList[at].fValid = valid ? TRUE : FALSE;
		gCharactersList[at].usSolID = valid ? SoldierID{rows[at].slot} : NOBODY;
		fSelectedListOfMercsForMapScreen[at] = valid && chosen[at] ? TRUE : FALSE;
	}
	bSelectedInfoChar = static_cast<INT16>(row);
	people.rows = std::move(rows);
	people.chosen = std::move(chosen);
	people.row = row;
	return true;
}

void Open(People& people, bool overSector)
{
	if (people.shown) return;
	people.vehicles = std::make_unique<std::array<VEHICLETYPE, VehiclePlaces>>();
	if (!people.team) people.team = std::make_unique<CoopCampaignTeam>();
	people.team->memberCount = 0;
	people.own = overSector ? std::make_unique<OwnSoldiers>() : nullptr;
	people.shown = true;
	people.repository = people.own ? &people.own->repository : &GetJa2SoldierRepository();
	people.clock = CaptureJa2CampaignClock();
	if (!people.own) TakeVehicles(people);
	people.selected = bSelectedInfoChar;
	people.minute = 0;
	people.teamRevision = 0;
	BindMapCharacterArrivalHost(&ArrivalOf);
}

void Close(People& people) noexcept
{
	if (!people.shown) return;
	Enter(people);
	// The panel shows these soldiers and one of their faces, the inventory their pockets.
	CloseCoopClientMapInventory();
	CloseCoopClientMapCharacter();
	people.shown = false;
	TakeAway(people);
	for (std::size_t at = 0; at < MostRows; ++at)
	{
		gCharactersList[at].fValid = FALSE;
		gCharactersList[at].usSolID = NOBODY;
		fSelectedListOfMercsForMapScreen[at] = FALSE;
	}
	bSelectedInfoChar = people.selected;
	if (people.own) Leave(people);
	else PutVehiclesBack(people);
	people.vehicles.reset();
	people.rows.clear();
	people.chosen.clear();
	people.row = -1;
	// The laptop puts the campaign's own options into stock's: they are asked for anew.
	people.rules = 0;
	people.repository = nullptr;
	people.own.reset();
	BindMapCharacterArrivalHost(nullptr);
	RestoreJa2CampaignClockSession(people.clock);
}

bool Show(People& people, const CoopClientMapPeopleView& view)
{
	const bool elsewhere = people.own ? !view.overSector : view.overSector || people.repository != &GetJa2SoldierRepository();
	if (people.shown && elsewhere) Close(people);
	const bool opened = !people.shown;
	Open(people, view.overSector);
	Enter(people);
	bool changed = TakeRules(people) || opened;
	if (changed || !people.laidOut) LayOut();
	people.laidOut = true;

	const std::uint32_t minute = view.worldSeconds / 60;
	if (minute != people.minute)
	{
		people.minute = minute;
		RestoreJa2CampaignClock(view.worldSeconds, view.worldSeconds);
		changed = true;
	}
	(void)SynchronizeCoopClientMercRecords();
	// Whoever served the records last, this is about what is on these soldiers.
	const std::uint64_t sheets = CoopClientBookChanges(CoopBookChapter::MercSheets) +
		CoopClientBookChanges(CoopBookChapter::MercItems);
	const bool newRows = TakeCharacters(people, view.characters);
	if (opened || newRows || sheets != people.sheets || view.team->revision != people.teamRevision ||
		view.team->sessionEpoch != people.teamSession || !StillThere(people))
	{
		people.sheets = sheets;
		people.teamRevision = view.team->revision;
		people.teamSession = view.team->sessionEpoch;
		*people.team = *view.team;
		PutTeam(people);
		changed = true;
	}
	// A picture of a battle that is over took the things with it.
	else Dress(people);
	return PutList(people, *view.list) || changed;
}
}

bool ShowCoopClientMapPeople(const CoopClientMapPeopleView& view) noexcept
{
	People& people = Map();
	const CoopClientMapStage stage;
	try
	{
		if (view.team && view.team->available && view.list) return Show(people, view);
	}
	catch (...) {}
	Close(people);
	return true;
}

void CloseCoopClientMapPeople() noexcept { Close(Map()); }
void CoopClientMapPeopleMakeRoom() noexcept { if (!Map().own) Close(Map()); }

CoopClientMapStage::CoopClientMapStage() noexcept
{
	++Map().stages;
	Enter(Map());
}
CoopClientMapStage::~CoopClientMapStage()
{
	if (--Map().stages == 0) Leave(Map());
}

bool CoopClientMapPeopleShown() noexcept { return Map().shown; }

TacticalActor* CoopClientMapPerson(TacticalEntityId merc) noexcept { return Map().shown ? SoldierOf(merc) : nullptr; }

const CoopMapCharacter* CoopClientMapCharacterOf(TacticalEntityId merc) noexcept { return More(Map(), merc); }

bool CoopClientMapMine(TacticalEntityId merc) noexcept
{
	return CoopClientMapAbout(merc).mine;
}

FullEngineCoopClientMapTeam::About CoopClientMapAbout(TacticalEntityId merc) noexcept
{
	FullEngineCoopClientMapTeam::About about;
	if (const CoopMapCharacter* const row = More(Map(), merc))
	{
		about.mine = row->mine;
		about.vehicle = row->vehicle;
		about.trainingStat = row->trainingStat;
	}
	return about;
}
