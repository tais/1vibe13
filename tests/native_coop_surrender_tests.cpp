#include "CoopClientTalkTarget.h"
#include "DedicatedCoopSurrender.h"
#include "DedicatedCoopAssignments.h"
#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopQuestions.h"
#include "Assignments.h"
#include "Facilities.h"
#include "GameSettings.h"
#include "Interface Control.h"
#include "Interface.h"
#include "Items.h"
#include "LaptopSave.h"
#include "Map Screen Interface.h"
#include "Squads.h"
#include "Strategic Town Loyalty.h"
#include "TacticalActorStateFlags.h"
#include "gameloop.h"
#include "mapscreen.h"
#include <Multiplayer/CoopAssignments.h>
#include "DedicatedCoopNativePrompt.h"
#include "DedicatedCoopPlayers.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopConversation.h"
#include "DedicatedCoopSpeech.h"
#include "Dialogue Control.h"
#include "Points.h"
#include "SpokenLineObserver.h"
#include "Animation Control.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "CampaignProfileCodes.h"
#include "GameSettings.h"
#include "NPC.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorVisibility.h"
#include "World Tile Map.h"
#include "SoldierRepository.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Civ Quotes.h"
#include "CampaignClockAdapter.h"
#include "Campaign Types.h"
#include "Creature Spreading.h"
#include "Game Event Hook.h"
#include "CampaignEventAdapter.h"
#include "Overhead.h"
#include "Game Clock.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "TacticalActorStateFlags.h"
#include "Vehicles.h"
#include "worlddef.h"
#include "Strategic Movement.h"
#include "StrategicGroupHost.h"
#include "ai.h"
#include "connect.h"
#include "interface Dialogue.h"
#include "ScreenMessageObserver.h"
#include "Font.h"
#include "Font Control.h"
#include "MemMan.h"
#include "message.h"
#include "PreBattle Interface.h"
#include "Simulation Command Legacy.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorPendingActionTypes.h"
#include "strategic.h"
#include "strategicmap.h"
#include "sgp.h"
#include "random.h"
#include "screenids.h"
#include <Engine/Core/SimulationRandom.h>
#include <chrono>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <thread>
#include <utility>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }
void MapScreenDefaultOkBoxCallback(UINT8 bExitValue);
void MineSpottedMessageBoxCallBack(UINT8 ubExitValue);
void DialogueMessageBoxCallBack(UINT8 ubExitValue);
extern UINT16 gusDialogueMessageBoxType;
extern BOOLEAN gfInMsgBox;
extern BOOLEAN fInMapMode;
extern HVOBJECT FontObjs[MAX_FONTS];
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

struct HistoryLine { UINT16 color; UINT8 priority; std::wstring text; };
std::vector<HistoryLine> told;
void KeepHistoryLine(UINT16 color, UINT8 priority, const CHAR16* text) { told.push_back({color, priority, text}); }

template<std::size_t N> void SetProfileName(CHAR16 (&name)[N], const CHAR16* text)
{
	std::size_t i = 0;
	for (; text[i] && i + 1 < N; ++i) name[i] = text[i];
	name[i] = 0;
}

// Stock's real message history, which wraps the lines, with an observer that keeps them.
class MessageHistory final
{
public:
	bool start()
	{
		CHECK(InstallGameSimulationRandom(20260929) == GameSimulationRandomInstallError::None, "native RNG installed");
		auto& game = GetGameContext();
		CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
			"native message fixture starts");
		CHECK(InitializeMemoryManager(), "native memory starts");
		if (failures) return false;
		auto* table = CreateEnglishTransTable();
		if (!table || !InitializeFontManager(8, table)) return false;
		glyphs_.resize(table->usNumberOfSymbols);
		MemFree(table);
		for (auto& glyph : glyphs_) { glyph.usWidth = 6; glyph.usHeight = 10; }
		font_.usNumberOfObjects = static_cast<UINT16>(glyphs_.size());
		font_.pETRLEObject = glyphs_.data();
		FontObjs[0] = &font_; TINYFONT1 = 0; FONT10ARIAL = 0;
		SetScreenMessageObserver(&KeepHistoryLine);
		return true;
	}
	void stop()
	{
		SetScreenMessageObserver(nullptr);
		ClearTacticalMessageQueue();
		FreeGlobalMessageList();
		FontObjs[0] = nullptr;
		ShutdownFontManager();
	}
private:
	std::vector<ETRLEObject> glyphs_;
	SGPVObject font_{};
};

// Creatures attack a town the players hold while nobody has the sector open: whoever is there beats them
// off, the players read who did, and nothing of stock's battle is left to stop the clock or to put
// creatures into the next sector.
int TestCreatureAttack()
{
	MessageHistory history;
	if (!history.start()) return 1;
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	RestoreJa2CampaignClock(3 * 86400, 3 * 86400);
	gTacticalStatus.fEnemyInSector = FALSE;
	auto& sector = SectorInfo[SEC_D13];
	StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 4)].fEnemyControlled = FALSE;

	auto& merc = *repository.resolve(0);
	merc.identity().id() = SoldierID{0}; merc.identity().incarnation() = 101; merc.identity().profile() = 21;
	merc.roster().active() = TRUE; merc.roster().team() = OUR_TEAM;
	merc.deployment().setSector(13, 4, 0); merc.deployment().groupId() = 20;
	merc.vitals().health() = merc.vitals().maximumHealth() = 100;
	CHECK(AdoptJa2TacticalEntity(merc), "native merc adopted");
	GROUP squad{}; PLAYERGROUP member{};
	squad.ubGroupID = 20; squad.usGroupTeam = OUR_TEAM; squad.ubGroupSize = 1; squad.ubTransportationMask = FOOT;
	squad.ubSectorX = 13; squad.ubSectorY = 4; squad.pPlayerList = &member;
	member.actor = GetJa2TacticalEntityId(merc);
	CHECK(gpGroupList == nullptr, "isolated native strategic groups"); gpGroupList = &squad;
	CHECK(AdoptJa2StrategicGroup(squad), "native squad adopted");
	if (failures) return 1;

	const auto attack = [&sector](const CHAR16* text)
	{
		told.clear(); sector.ubDayOfLastCreatureAttack = 0;
		UnLockPauseState(); UnPauseGame();
		CreatureAttackTown(SEC_D13, TRUE);
		CHECK(told.size() == 1 && told[0].text.rfind(L"Creatures attacked ", 0) == 0 && told[0].priority == MSG_INTERFACE &&
			told[0].text.size() > std::wcslen(text) && told[0].text.compare(told[0].text.size() - std::wcslen(text), std::wstring::npos, text) == 0,
			"both players read once who beat the creatures off");
		CHECK(!GamePaused() && !PauseStateLocked() && !gfPreBattleInterfaceActive && !gfAutomaticallyStartAutoResolve,
			"the clock is free and no battle waits");
		CHECK(gubCreatureBattleCode == CREATURE_BATTLE_CODE_NONE && !gubNumCreaturesAttackingTown && !gubSectorIDOfCreatureAttack,
			"no creatures are left for the next sector that loads");
		CHECK(sector.ubDayOfLastCreatureAttack == GetWorldDay(), "stock's day of the attack is kept");
	};
	attack(L". Your mercs beat them off.");
	sector.ubNumberOfCivsAtLevel[REGULAR_MILITIA] = 5;
	attack(L". Your mercs beat them off.");
	squad.ubSectorX = 9; squad.ubSectorY = 1;
	attack(L". The militia beat them off.");
	CHECK(sector.ubNumberOfCivsAtLevel[REGULAR_MILITIA] == 5, "the militia lose nobody");

	// They come into the sector the players stand in: stock's lock on the clock would stay for good, because
	// nobody on a server leaves the map screen. (A client of the old multiplayer puts no creatures there itself.)
	squad.ubSectorX = 13; squad.ubSectorY = 4;
	{
		const bool networked = is_networked;
		[[maybe_unused]] const auto screen = OverrideCurrentScreen(GAME_SCREEN);
		SetJa2TacticalWorldSector(13, 4, 0); is_networked = true;
		for (const bool coop : {true, false})
		{
			if (!coop) InstallDedicatedServerOptions(DedicatedServerOptions{});
			told.clear(); UnLockPauseState(); UnPauseGame();
			CreatureAttackTown(SEC_D13, TRUE);
			CHECK(told.empty() && gubCreatureBattleCode == CREATURE_BATTLE_CODE_TACTICALLYADD && GamePaused(), "they come into the loaded sector");
			CHECK((PauseStateLocked() != FALSE) != coop, "and only stock's own game locks the clock");
			ResetCreatureAttackVariables(); UnLockPauseState(); UnPauseGame();
		}
		InstallDedicatedServerOptions(options);
		is_networked = networked;
	}

	// A raid that finds a battle going on comes again as a raid.
	NotifyJa2TacticalWorldLoaded(1);
	gTacticalStatus.fEnemyInSector = TRUE;
	for (const auto& [raid, event] : {std::pair{CREATURE_ATTACK_TYPE_BLOODCAT, EVENT_BLOODCAT_ATTACK},
		std::pair{CREATURE_ATTACK_TYPE_ZOMBIE, EVENT_ZOMBIE_ATTACK}, std::pair{CREATURE_ATTACK_TYPE_BANDIT, EVENT_BANDIT_ATTACK}})
	{
		GetJa2CampaignEventQueue().clear();
		CreatureAttackTown_OtherCreatures(SEC_D13, static_cast<UINT8>(raid));
		const auto* again = GetJa2CampaignEventQueue().head();
		CHECK(GetJa2CampaignEventQueue().size() == 1 && again && again->callbackId == event && again->parameter == SEC_D13, "a raid that has to wait stays a raid");
	}
	GetJa2CampaignEventQueue().clear();
	gTacticalStatus.fEnemyInSector = FALSE;
	NotifyJa2TacticalWorldUnloaded();

	gpGroupList = nullptr;
	ReleaseJa2TacticalEntity(merc);
	history.stop();
	std::puts(failures ? "native co-op creature attack: FAIL" : "native co-op creature attack: PASS");
	return failures ? 1 : 0;
}

// Stock's assignment menu from the server: the lines stock shows for a merc, the orders behind
// them, and what stock asks about assignments later on.
int TestAssignments()
{
	using Box = CoopSession::CoopAssignBox;
	using Shade = CoopSession::CoopAssignShade;
	using Act = CoopSession::CoopAssignAct;
	using Work = CoopSession::CoopAssignWork;
	using Ask = CoopSession::CoopAssignAsk;
	using Outcome = CoopSession::CoopBookOutcome;
	using Answer = CoopSession::CoopBookAnswer;
	constexpr auto Chapter = CoopSession::CoopBookChapter::Assignments;
	MessageHistory history;
	if (!history.start()) return 1;
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	fInMapMode = TRUE;
	guiTacticalInterfaceFlags |= INTERFACE_MAPSCREEN;
	RestoreJa2CampaignClock(3 * 86400, 3 * 86400);
	gbPlayerNum = OUR_TEAM;
	gTacticalStatus.fEnemyInSector = FALSE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	gGameOptions.fNewTraitSystem = FALSE; gGameOptions.ubSquadSize = 6;
	auto& ini = gGameExternalOptions;
	ini.ubTrainingSkillMin = 1; ini.ubTrainingSkillMax = 100; ini.ubMinSkillToTeach = 50;
	ini.ubAssignmentUnitsPerDay = 24; ini.ubSelfTrainingDivisor = ini.ubInstructedTrainingDivisor = 1000;
	ini.ubDoctoringRateDivisor = ini.ubRepairRateDivisor = ini.ubCleaningRateDivisor = 2400; ini.iTrainingSquadSize = 5;
	ini.iMinLoyaltyToTrain = 20; ini.iMilitiaTrainingCost = 750; ini.iMaxMilitiaPerSector = 20;
	// Work costs breath and teaches: stock divides by these, and no game has a 0 there (the
	// ini files' smallest is 1, and every person in MercProfiles.xml has a level).
	APBPConstants[AP_MAXIMUM] = APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
	ini.usHealthSubpointsToImprove = ini.usStrengthSubpointsToImprove = ini.usDexteritySubpointsToImprove =
		ini.usAgilitySubpointsToImprove = ini.usWisdomSubpointsToImprove = 50;
	ini.usMarksmanshipSubpointsToImprove = ini.usMedicalSubpointsToImprove = ini.usMechanicalSubpointsToImprove =
		ini.usExplosivesSubpointsToImprove = ini.usLeadershipSubpointsToImprove = 25;
	ini.usLevelSubpointsToImprove = 350;

	// A town of two sectors, with a hospital and a prison in the first.
	for (const INT16 x : {INT16{9}, INT16{10}}) StrategicMap[CALCULATE_STRATEGIC_INDEX(x, 1)].bNameId = OMERTA;
	pTownNamesList[0] = OMERTA; pTownLocationsList[0] = CALCULATE_STRATEGIC_INDEX(9, 1); pTownNamesList[1] = 0;
	gfTownUsesLoyalty[OMERTA] = TRUE; gfMilitiaAllowedInTown[OMERTA] = TRUE;
	gTownLoyalty[OMERTA].fStarted = TRUE; gTownLoyalty[OMERTA].ubRating = 50;
	NUM_FACILITY_TYPES = 3;
	constexpr std::uint8_t Hospital = 1, Prison = 2;
	auto& hospital = gFacilityTypes[Hospital];
	auto& prison = gFacilityTypes[Prison];
	SetProfileName(hospital.szFacilityName, L"Hospital"); SetProfileName(prison.szFacilityName, L"Prison");
	hospital.ubTotalStaffLimit = prison.ubTotalStaffLimit = 4; hospital.ubMilitiaTrainersAllowed = 4;
	hospital.AssignmentData[FAC_STAFF].ubStaffLimit = 1; hospital.AssignmentData[FAC_STAFF].sCostPerHour = 50;
	hospital.AssignmentData[FAC_REST].ubStaffLimit = 2; hospital.AssignmentData[FAC_REST].ubMinimumMedical = 90;
	prison.AssignmentData[FAC_INTERROGATE_PRISONERS].ubStaffLimit = 2;
	prison.AssignmentData[FAC_INTERROGATE_PRISONERS].usPrisonBaseLimit = 20;
	gFacilityLocations[SECTOR(9, 1)][Hospital].fFacilityHere = gFacilityLocations[SECTOR(9, 1)][Prison].fFacilityHere = TRUE;
	LaptopSaveInfo.iCurrentBalance = 5000;

	InitSquads();
	const auto hire = [&](unsigned slot, INT8 skill) -> TacticalActor&
	{
		auto& merc = *repository.resolve(slot);
		merc.identity().id() = SoldierID{static_cast<UINT16>(slot)}; merc.identity().incarnation() = 101 + slot;
		merc.identity().profile() = static_cast<UINT8>(21 + slot); merc.identity().bodyType() = REGMALE;
		merc.roster().active() = TRUE; merc.roster().team() = OUR_TEAM; merc.roster().inSector() = FALSE;
		merc.deployment().setSector(9, 1, 0); merc.deployment().groupId() = 0;
		merc.vitals().health() = merc.vitals().maximumHealth() = 80;
		merc.vitals().breath() = merc.vitals().maximumBreath() = 100;
		auto& stats = merc.statistics();
		stats.strength() = stats.dexterity() = stats.agility() = stats.wisdom() = stats.leadership() = skill;
		stats.marksmanship() = stats.medical() = stats.mechanical() = stats.explosives() = skill;
		stats.experienceLevel() = 4;
		auto& person = gMercProfiles[merc.identity().profile()];
		person.bLife = person.bLifeMax = 80; person.bExpLevel = 4;
		person.bStrength = person.bDexterity = person.bAgility = person.bWisdom = person.bLeadership = skill;
		person.bMarksmanship = person.bMedical = person.bMechanical = person.bExplosive = skill;
		merc.assignment().current() = merc.assignment().previous() = NO_ASSIGNMENT;
		CHECK(AdoptJa2TacticalEntity(merc) && AddCharacterToSquad(&merc, FIRST_SQUAD), "a merc in the first squad");
		return merc;
	};
	auto& teacher = hire(0, 60);
	auto& pupil = hire(1, 30);
	if (failures) return 1;

	// What reaches a client.
	CoopSession::CoopBookView map;
	map.strategic = true;
	CoopSession::CoopBookPublisher book;
	CoopSession::CoopBookStore client;
	const CoopSession::TransportPeer line{};
	const auto bring = [&]
	{
		// The server brings two mercs up to date every fifth of a second.
		std::this_thread::sleep_for(std::chrono::milliseconds(220));
		WriteDedicatedCoopAssignments(map, book);
		for (unsigned frame = 0; frame < 8; ++frame)
			book.flush(line, 7, [&](const std::uint8_t* bytes, std::size_t size) { return client.receive(bytes, size, 7); });
	};
	const auto menuOf = [&](const TacticalActor& merc)
	{
		bring();
		CoopSession::CoopAssignMenu menu;
		for (std::uint8_t page = CoopSession::CoopAssignFirstMenuPage; page < 5; ++page)
			if (const auto* const written = client.page(Chapter, page))
				if (CoopSession::ReadCoopAssignMenu(written->bytes, menu) && menu.merc == GetJa2TacticalEntityId(merc)) return menu;
		return CoopSession::CoopAssignMenu{};
	};
	const auto boxOf = [](const CoopSession::CoopAssignMenu& menu, Box kind, std::uint8_t key = 0)
	{
		for (const auto& box : menu.boxes)
			if (box.kind == kind && box.key == key) return box;
		return CoopSession::CoopAssignBoxPage{};
	};
	const auto mainLine = [&](const CoopSession::CoopAssignMenu& menu, unsigned place)
	{
		if (!menu.boxes.empty())
			for (const auto& one : menu.boxes.front().lines)
				if (one.place == place) return one;
		CoopSession::CoopAssignLine none;
		none.place = 0xFF;
		return none;
	};
	const auto listed = [&](const CoopSession::CoopAssignMenu& menu, unsigned place) { return mainLine(menu, place).place == place; };
	const auto question = [&]
	{
		bring();
		std::vector<CoopSession::CoopAssignQuestion> asked;
		if (const auto* const page = client.page(Chapter, CoopSession::CoopAssignQuestionPage))
			CHECK(CoopSession::ReadCoopAssignQuestions(page->bytes, asked), "the questions can be read");
		return asked.size() == 1 ? asked.front() : CoopSession::CoopAssignQuestion{};
	};
	CoopSession::CoopAssignOrder wanted;
	const auto send = [&]
	{
		CoopSession::CoopBookWriter bytes;
		CoopSession::WriteCoopAssignOrder(bytes, wanted);
		CoopSession::CoopBookOrder order;
		order.kind = CoopSession::CoopAssignWorkOrder; order.bytes = bytes.bytes();
		return RunDedicatedCoopAssignOrder(map, order);
	};
	const auto order = [&](const TacticalActor& merc, Work work, unsigned a = 0, unsigned b = 0, unsigned agreed = 0)
	{
		wanted = {};
		wanted.merc = GetJa2TacticalEntityId(merc);
		wanted.x = 9; wanted.y = 1; wanted.work = work;
		wanted.a = static_cast<std::uint8_t>(a); wanted.b = static_cast<std::uint8_t>(b); wanted.agreed = agreed;
		return send();
	};
	const auto reply = [&](std::uint32_t number, unsigned choice)
	{
		CoopSession::CoopBookWriter bytes;
		CoopSession::WriteCoopAssignReply(bytes, {number, static_cast<std::uint8_t>(choice)});
		CoopSession::CoopBookOrder sent;
		sent.kind = CoopSession::CoopAssignReplyOrder; sent.bytes = bytes.bytes();
		return RunDedicatedCoopAssignReply(map, sent);
	};
	const auto now = [](const TacticalActor& merc) { return static_cast<int>(merc.assignment().current()); };

	const auto menu = menuOf(teacher);
	CHECK(!menu.boxes.empty() && menu.boxes.front().kind == Box::Main && menu.x == 9 && menu.y == 1 && menu.z == 0, "a menu for the merc");
	CHECK(listed(menu, ASSIGN_MENU_TRAIN) && listed(menu, ASSIGN_MENU_MOVE_ITEMS) && listed(menu, ASSIGN_MENU_EXPLORATION) &&
		listed(menu, ASSIGN_MENU_FACILITY), "what stock offers a healthy merc in a town");
	CHECK(mainLine(menu, ASSIGN_MENU_ADMINISTRATION).shade == Shade::Yellow, "with nobody to administrate for stock's line is yellow");
	CHECK(!listed(menu, ASSIGN_MENU_REPAIR) && !listed(menu, ASSIGN_MENU_SNITCH) && !listed(menu, ASSIGN_MENU_RADIO_SCAN) &&
		!listed(menu, ASSIGN_MENU_SPY) && !listed(menu, ASSIGN_MENU_FORTIFY), "without a toolkit, the skill, cover or a plan those stay gray");
	const auto training = boxOf(menu, Box::Training);
	CHECK(training.lines.size() == 5 && training.lines[0].act == Act::Open && training.lines[1].shade == Shade::Yellow &&
		training.lines[2].act == Act::Open && training.lines[3].act == Act::Open && training.lines[4].act == Act::Close,
		"stock's five lines of the training box");
	const auto works = [](const CoopSession::CoopAssignBoxPage& box, Work work)
	{
		unsigned count = 0;
		for (const auto& one : box.lines) count += one.work == work;
		return count;
	};
	CHECK(works(boxOf(menu, Box::Attribute, 1), Work::TrainTeammate) == NUM_TRAINABLE_STATS &&
		works(boxOf(menuOf(pupil), Box::Attribute, 1), Work::TrainTeammate) == 1 &&
		works(boxOf(menuOf(pupil), Box::Attribute, 2), Work::TrainByOther) == NUM_TRAINABLE_STATS,
		"who knows enough to teach: the pupil is only healthy enough");
	const auto sectors = boxOf(menu, Box::MoveItems);
	CHECK(sectors.lines.size() == 6 && works(sectors, Work::MoveItems) == 5 && sectors.lines[1].a == SECTOR(10, 1),
		"items can come from the town and the sectors beside it");
	const auto places = boxOf(menu, Box::Facility);
	CHECK(places.lines.size() == 3 && places.lines[0].text == L"Hospital" && places.lines[1].text == L"Prison" &&
		places.lines[2].act == Act::Close, "the facilities of the sector");
	const auto inHospital = boxOf(menu, Box::FacilityWork, Hospital);
	CHECK(inHospital.lines.size() == 3 && inHospital.lines[0].work == Work::Facility && inHospital.lines[0].b == FAC_STAFF &&
		inHospital.lines[0].shade == Shade::Green && inHospital.lines[1].b == FAC_REST && inHospital.lines[1].shade == Shade::Yellow,
		"the work there, yellow when the merc lacks something");
	CHECK(boxOf(menu, Box::Prisoners).lines.size() == PRISONER_MENU_CANCEL + 1u, "whom to question first");

	CHECK(order(teacher, Work::Exploration).outcome == Outcome::Applied && now(teacher) == EXPLORATION &&
		teacher.deployment().groupId() && teacher.deployment().groupId() != pupil.deployment().groupId(), "exploring, off the squad");
	CHECK(order(teacher, Work::TrainTeammate, STRENGTH).outcome == Outcome::Applied && now(teacher) == TRAIN_TEAMMATE &&
		teacher.assignment().trainingStat() == STRENGTH, "teaching strength");
	CHECK(order(pupil, Work::TrainByOther, STRENGTH).outcome == Outcome::Applied && now(pupil) == TRAIN_BY_OTHER, "and learning it");
	CHECK(order(pupil, Work::TrainTeammate, STRENGTH).outcome == Outcome::Refused && now(pupil) == TRAIN_BY_OTHER, "too weak to teach");
	CHECK(order(teacher, Work::Fortify).outcome == Outcome::Refused, "nothing planned to fortify");
	SectorInfo[SECTOR(9, 1)].dFortification_MaxPossible = 10;
	CHECK(listed(menuOf(teacher), ASSIGN_MENU_FORTIFY) && order(teacher, Work::Fortify).outcome == Outcome::Applied &&
		now(teacher) == FORTIFICATION, "a plan to fortify");
	CHECK(order(teacher, Work::Administration).outcome == Outcome::Applied && now(teacher) == ADMINISTRATION, "a yellow line still works");
	CHECK(order(teacher, Work::MoveItems, SECTOR(10, 1)).outcome == Outcome::Applied && now(teacher) == MOVE_EQUIPMENT &&
		order(teacher, Work::MoveItems, SECTOR(5, 5)).outcome == Outcome::Stale && order(teacher, Work::MoveItems, SECTOR(10, 1), 1).outcome == Outcome::Invalid,
		"items from a sector of the list only");
	for (const Work work : {Work::RadioScan, Work::SpyConceal, Work::SpyIntel, Work::SnitchOff, Work::Propaganda, Work::Rumours, Work::RepairItems,
		Work::RepairVehicle, Work::RepairSam, Work::RepairRobot, Work::TrainWorkers, Work::Diagnose, Work::TreatSector, Work::Bury})
		CHECK(order(teacher, work).outcome == Outcome::Refused && now(teacher) == MOVE_EQUIPMENT, "a line stock keeps gray is refused");

	// The disease box is there in a campaign with diseases only, with all its lines.
	CHECK(!listed(menuOf(teacher), ASSIGN_MENU_DOCTOR_DIAGNOSIS) && boxOf(menuOf(teacher), Box::Disease).lines.empty(), "no diseases, no box");
	gGameExternalOptions.fDisease = TRUE;
	const auto disease = boxOf(menuOf(teacher), Box::Disease);
	CHECK(listed(menuOf(teacher), ASSIGN_MENU_DOCTOR_DIAGNOSIS) && disease.lines.size() == 4 && disease.lines[0].work == Work::Diagnose &&
		disease.lines[1].work == Work::TreatSector && disease.lines[2].work == Work::Bury && disease.lines[2].shade == Shade::Green &&
		disease.lines[2].text == L"Burial" && disease.lines[3].act == Act::Close, "stock's box for diseases");
	CHECK(order(teacher, Work::Bury).outcome == Outcome::Applied && now(teacher) == BURIAL &&
		order(teacher, Work::TreatSector).outcome == Outcome::Applied && now(teacher) == DISEASE_DOCTOR_SECTOR &&
		order(teacher, Work::Diagnose).outcome == Outcome::Applied && now(teacher) == DISEASE_DIAGNOSE, "and its three kinds of work");
	gGameExternalOptions.fDisease = FALSE;
	CHECK(order(teacher, Work::MoveItems, SECTOR(10, 1)).outcome == Outcome::Applied, "back to moving items");

	// Facilities: stock's reasons, its price and its debt.
	const Answer lacks = order(teacher, Work::Facility, Hospital, FAC_REST);
	CHECK(lacks.outcome == Outcome::Refused && !lacks.text.empty() && !lacks.detail && now(teacher) == MOVE_EQUIPMENT,
		"stock's box says what the merc lacks");
	const Answer price = order(teacher, Work::Facility, Hospital, FAC_STAFF);
	CHECK(price.outcome == Outcome::Refused && CoopSession::CoopAssignAskOf(price.detail) == Ask::FacilityCost &&
		CoopSession::CoopAssignAskSum(price.detail) == 50 && price.text.find(L"50") != std::wstring::npos && now(teacher) == MOVE_EQUIPMENT,
		"the price is asked before anything changes");
	CHECK(order(teacher, Work::Facility, Hospital, FAC_STAFF, 41).detail == price.detail, "another price than the one agreed to is asked again");
	giTotalOwedForFacilityOperationsToday = 120;
	const Answer debt = order(teacher, Work::Facility, Hospital, FAC_STAFF, 51);
	CHECK(debt.outcome == Outcome::Refused && CoopSession::CoopAssignAskOf(debt.detail) == Ask::FacilityDebt &&
		CoopSession::CoopAssignAskSum(debt.detail) == 120 && !debt.text.empty(), "the debt comes first");
	CHECK(order(teacher, Work::PayFacilityDebt, 0, 0, 100).outcome == Outcome::Stale && giTotalOwedForFacilityOperationsToday == 120,
		"nobody pays another sum than they agreed to");
	giTotalOwedForFacilityOperationsToday = 0;
	CHECK(order(teacher, Work::Facility, Hospital, FAC_STAFF, 51).outcome == Outcome::Applied && now(teacher) == FACILITY_STAFF &&
		teacher.assignment().facilityType() == Hospital, "agreed, and at work");
	const Answer full = order(pupil, Work::Facility, Hospital, FAC_STAFF, 51);
	CHECK(full.outcome == Outcome::Refused && !full.text.empty() && now(pupil) == TRAIN_BY_OTHER, "one place, and it is taken");
	const Answer interrogation = order(teacher, Work::Facility, Prison, FAC_INTERROGATE_PRISONERS);
	CHECK(interrogation.outcome == Outcome::Applied && CoopSession::CoopAssignAskOf(interrogation.detail) == Ask::Prisoners &&
		now(teacher) == FACILITY_INTERROGATE_PRISONERS, "questioning prisoners opens the box of prisoners");
	CHECK(order(teacher, Work::Interrogate, PRISONER_MENU_ADMIN).outcome == Outcome::Applied &&
		(teacher.featureFlags().secondaryFlags() & SOLDIER_INTERROGATE_ALL) == SOLDIER_INTERROGATE_ADMIN &&
		boxOf(menuOf(teacher), Box::Prisoners).lines[PRISONER_MENU_ADMIN].shade == Shade::Gray, "the chosen ones are gray then");
	CHECK(boxOf(menuOf(teacher), Box::Prisoners).lines[PRISONER_MENU_ADMIN].work == Work::Interrogate &&
		order(teacher, Work::Interrogate, PRISONER_MENU_ADMIN).outcome == Outcome::Applied, "and as in stock a click on them keeps them");
	CHECK(order(pupil, Work::Interrogate, PRISONER_MENU_ADMIN).outcome == Outcome::Stale, "only for somebody who questions them");
	CHECK(order(teacher, Work::Facility, Hospital, FAC_DOCTOR).outcome == Outcome::Stale &&
		order(teacher, Work::Facility, 0, FAC_STAFF).outcome == Outcome::Invalid, "work the facility does not have");

	// Orders that come too late or make no sense.
	(void)order(teacher, Work::Exploration);
	wanted.work = Work::Fortify; wanted.x = 10;
	CHECK(send().outcome == Outcome::Stale, "the merc is somewhere else by now");
	wanted.x = 9; wanted.merc.incarnation += 1;
	CHECK(send().outcome == Outcome::Stale, "somebody else has their place");
	map.strategic = false;
	CHECK(order(teacher, Work::Fortify).outcome == Outcome::NotNow, "not while a sector is loaded");
	map.strategic = true;
	CoopSession::CoopBookOrder nonsense;
	nonsense.kind = CoopSession::CoopAssignWorkOrder; nonsense.bytes = {1, 2, 3};
	CHECK(RunDedicatedCoopAssignOrder(map, nonsense).outcome == Outcome::Invalid && now(teacher) == EXPLORATION, "nonsense changes nothing");
	pupil.vitals().health() = OKLIFE - 1;
	CHECK(order(pupil, Work::Exploration).outcome == Outcome::Refused && now(pupil) == TRAIN_BY_OTHER, "an unconscious merc does no work");
	pupil.vitals().health() = 80;

	// Whoever walks has no menu, and everybody else keeps their page.
	const auto whoseMenu = [&](unsigned page)
	{
		CoopSession::CoopAssignMenu read;
		const auto* const written = client.page(Chapter, static_cast<std::uint8_t>(page));
		return written && CoopSession::ReadCoopAssignMenu(written->bytes, read) ? read.merc : TacticalEntityId{};
	};
	constexpr unsigned FirstPage = CoopSession::CoopAssignFirstMenuPage;
	teacher.deployment().beginStrategicTransit();
	bring();
	CHECK(!client.page(Chapter, FirstPage) && whoseMenu(FirstPage + 1) == GetJa2TacticalEntityId(pupil), "the others are not sent again");
	teacher.deployment().completeStrategicTransit();
	bring();
	CHECK(whoseMenu(FirstPage) == GetJa2TacticalEntityId(teacher) && whoseMenu(FirstPage + 1) == GetJa2TacticalEntityId(pupil),
		"and who arrives gets the free page");

	// A SAM site to repair, and the two orders that went out before this menu came.
	using Kind = DedicatedCoopAssignmentKind;
	using Code = DedicatedCoopAssignmentCode;
	constexpr UINT16 Tools = 10, Bandages = 11, RadioSet = 12;
	for (const UINT16 item : {Tools, Bandages, RadioSet}) Item[item].ubPerPocket = 1;
	Item[Tools].usItemClass = IC_KIT; Item[Tools].usItemFlag2 |= ITEM_toolkit;
	Item[Bandages].usItemClass = IC_MEDKIT; Item[Bandages].usItemFlag2 |= ITEM_medicalkit;
	Item[RadioSet].usItemClass = IC_MISC; Item[RadioSet].usItemFlag |= RADIO_SET;
	const auto give = [](TacticalActor& merc, UINT16 item)
	{
		OBJECTTYPE& hand = merc.inventory()[HANDPOS];
		hand.initialize();
		hand.usItem = item; hand.ubNumberOfObjects = 1;
		hand[0]->data.objectStatus = 100;
	};
	const auto plain = [](const TacticalActor& merc, Kind kind, unsigned parameter)
	{
		return ApplyDedicatedCoopAssignment(GetJa2TacticalEntityId(merc), static_cast<std::uint8_t>(kind), static_cast<std::uint8_t>(parameter));
	};
	give(teacher, Tools);
	CHECK(!listed(menuOf(teacher), ASSIGN_MENU_REPAIR), "tools, and nothing that is broken");
	NUMBER_OF_SAMS = 1; pSamList[0] = SECTOR(9, 1); gpSamSectorX[0] = 9; gpSamSectorY[0] = 1;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].bSAMCondition = 50;
	teacher.statistics().skillTrait(0) = ELECTRONICS_OT;
	const auto broken = menuOf(teacher);
	const auto repairs = boxOf(broken, Box::Repair);
	CHECK(listed(broken, ASSIGN_MENU_REPAIR) && repairs.lines.size() == 3 && repairs.lines[0].work == Work::RepairSam &&
		repairs.lines[0].shade == Shade::Green && repairs.lines[1].shade == Shade::Gray && repairs.lines[2].act == Act::Close,
		"the SAM site above the items, of which none are broken");
	CHECK(order(teacher, Work::RepairSam).outcome == Outcome::Applied && now(teacher) == REPAIR && teacher.assignment().fixingSamSiteState(),
		"repairing the SAM site");
	CHECK(plain(teacher, Kind::Repair, 0) == Code::Applied && now(teacher) == REPAIR && !teacher.assignment().fixingSamSiteState(),
		"Items takes the same merc off the SAM site");
	CHECK(plain(teacher, Kind::Repair, 0) == Code::Unchanged, "and once is enough");
	NUMBER_OF_SAMS = 0;
	(void)order(teacher, Work::Exploration);
	teacher.assignment().current() = TRAIN_SELF; teacher.assignment().trainingStat() = STRENGTH; teacher.assignment().facilityType() = Hospital;
	CHECK(plain(teacher, Kind::TrainSelf, STRENGTH + 1) == Code::Applied && now(teacher) == TRAIN_SELF &&
		teacher.assignment().facilityType() == -1, "practising alone ends the same practice in a facility");
	CHECK(plain(teacher, Kind::TrainSelf, STRENGTH + 1) == Code::Unchanged, "which is no change the second time");

	// The snitch and the radio.
	gMercProfiles[pupil.identity().profile()].bSkillTraits[0] = SNITCH_NT;
	const auto snitch = menuOf(pupil);
	CHECK(listed(snitch, ASSIGN_MENU_SNITCH) && boxOf(snitch, Box::Snitch).lines.size() == 3 &&
		boxOf(snitch, Box::Snitch).lines[1].shade == Shade::Green && boxOf(snitch, Box::SnitchToggle).lines.size() == 5 &&
		boxOf(snitch, Box::SnitchToggle).lines[0].act == Act::Nothing && boxOf(snitch, Box::SnitchToggle).lines[1].work == Work::SnitchOff,
		"the snitch's boxes: they report, so only the other line can be chosen");
	const int before = now(pupil);
	CHECK(order(pupil, Work::SnitchOff).outcome == Outcome::Applied && now(pupil) == before &&
		(pupil.featureFlags().secondaryFlags() & SOLDIER_SNITCHING_OFF) &&
		boxOf(menuOf(pupil), Box::SnitchToggle).lines[0].work == Work::SnitchOn, "told to keep quiet, at the same work");
	CHECK(order(pupil, Work::Propaganda).outcome == Outcome::Applied && now(pupil) == SNITCH_SPREAD_PROPAGANDA &&
		order(pupil, Work::Rumours).outcome == Outcome::Applied && now(pupil) == SNITCH_GATHER_RUMOURS, "propaganda, then rumours");
	gfTownUsesLoyalty[OMERTA] = FALSE;
	const auto idle = boxOf(menuOf(pupil), Box::Snitch);
	CHECK(idle.lines.size() == 3 && idle.lines[1].shade == Shade::Gray && idle.lines[1].act == Act::Open &&
		order(pupil, Work::Rumours).outcome == Outcome::Refused, "where nobody listens the line is gray and still opens stock's box");
	gfTownUsesLoyalty[OMERTA] = TRUE;
	gMercProfiles[pupil.identity().profile()].bSkillTraits[0] = 0;
	give(pupil, RadioSet);
	pupil.statistics().skillTrait(0) = RADIO_OPERATOR_NT;
	CHECK(listed(menuOf(pupil), ASSIGN_MENU_RADIO_SCAN) && order(pupil, Work::RadioScan).outcome == Outcome::Applied &&
		now(pupil) == RADIO_SCAN, "listening to the army's radio");
	pupil.statistics().skillTrait(0) = 0;

	// An operation: stock asks before the doctor starts.
	gGameOptions.fNewTraitSystem = TRUE;
	gSkillTraitValues.ubMaxNumberOfTraits = gSkillTraitValues.ubNumberOfMajorTraitsAllowed = 2;
	gSkillTraitValues.ubDONumberTraitsNeededForSurgery = 1; gSkillTraitValues.ubDOSurgeryHealPercentBase = 50;
	give(teacher, Bandages);
	teacher.statistics().skillTrait(0) = DOCTOR_NT;
	pupil.vitals().health() = 50; pupil.vitals().healableInjury() = 2000;
	const Answer lies = order(pupil, Work::Patient);
	CHECK(lies.outcome == Outcome::Applied && !lies.detail && now(pupil) == PATIENT, "nobody doctors yet, so there is nothing to ask");
	const Answer operation = order(teacher, Work::Doctor);
	CHECK(operation.outcome == Outcome::Applied && CoopSession::CoopAssignAskOf(operation.detail) == Ask::Surgery && !operation.text.empty() &&
		now(teacher) == DOCTOR && pupil.vitals().health() == 50, "a doctor, and stock's question whether to operate");
	const Answer healed = order(teacher, Work::Operate);
	CHECK(healed.outcome == Outcome::Applied && healed.text == L"Healed!" && pupil.vitals().health() > 50 && !pupil.vitals().healableInjury(),
		"the YES operates and stock says how it went");
	CHECK(order(teacher, Work::Operate).outcome == Outcome::Stale, "the other player's YES operates on nobody twice");
	gGameOptions.fNewTraitSystem = FALSE;
	teacher.statistics().skillTrait(0) = 0;
	pupil.vitals().health() = 80;

	// Where the prisoners go: they wait in the first prison until a player says so.
	const INT16 first = SECTOR(13, 3), second = SECTOR(9, 9);
	const std::vector<std::pair<INT16, STR16>> prisons{{first, L"First"}, {second, L"Second"}};
	INT16 captured[PRISONER_MAX] = {};
	captured[PRISONER_REGULAR] = 3; captured[PRISONER_ELITE] = 1;
	const auto held = [](INT16 sector, int kind) { return static_cast<int>(SectorInfo[sector].uiNumberOfPrisonersOfWar[kind]); };
	CHECK(AskDedicatedCoopPrisonersWhereTo(L"Where to?", prisons, captured, 9, 1) && held(first, PRISONER_REGULAR) == 3 &&
		held(first, PRISONER_ELITE) == 1, "nobody can lose them while the question stands");
	auto asked = question();
	CHECK(asked.number && asked.text == L"Where to?" && asked.choices.size() == 2 && asked.choices[1] == L"Second", "stock's list for the players");
	CHECK(reply(asked.number, 2).outcome == Outcome::Invalid && question().number == asked.number, "no such entry");
	// The server stops and comes back: the save's own bytes, then the same question.
	const auto restarted = [&]
	{
		std::optional<DedicatedCoopQuestionSaveState> open;
		std::vector<std::uint8_t> section;
		DedicatedCoopQuestionSaveState loaded;
		CHECK(CaptureDedicatedCoopQuestions(open) && open && EncodeDedicatedCoopQuestionSaveState(*open, section) &&
			DecodeDedicatedCoopQuestionSaveState(section, loaded), "the save carries the question");
		BeginDedicatedCoopQuestions();
		CHECK(!question().number, "a new session has no questions");
		StageDedicatedCoopQuestions(std::optional<DedicatedCoopQuestionSaveState>(std::move(loaded)));
		BeginDedicatedCoopQuestions();
	};
	restarted();
	CHECK(question().number > asked.number && reply(asked.number, 1).outcome == Outcome::Stale && held(first, PRISONER_REGULAR) == 3,
		"after the stop it stands again, under a number of its own");
	asked = question();
	CHECK(asked.text == L"Where to?" && asked.choices.size() == 2 && asked.choices[1] == L"Second", "with the same entries");
	SectorInfo[first].uiNumberOfPrisonersOfWar[PRISONER_REGULAR] = 2; // one got away meanwhile
	CHECK(reply(asked.number, 1).outcome == Outcome::Applied && !held(first, PRISONER_REGULAR) && !held(first, PRISONER_ELITE) &&
		held(second, PRISONER_REGULAR) == 2 && held(second, PRISONER_ELITE) == 1, "they go where the player said");
	CHECK(reply(asked.number, 0).outcome == Outcome::Stale && !question().number, "the other player's answer comes too late");
	// The army goes on while the question stands.
	const auto lost = [](INT16 sector, BOOLEAN army) { StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(sector)].fEnemyControlled = army; };
	CHECK(AskDedicatedCoopPrisonersWhereTo(L"Where to?", prisons, captured, 9, 1), "more prisoners");
	asked = question();
	lost(second, TRUE);
	const auto shorter = question();
	CHECK(asked.choices.size() == 2 && shorter.number && shorter.number != asked.number && shorter.choices.size() == 1 && shorter.choices[0] == L"First" &&
		reply(asked.number, 1).outcome == Outcome::Stale && held(first, PRISONER_REGULAR) == 3, "nobody can be sent to a prison the army took");
	lost(second, FALSE);
	lost(first, TRUE);
	CHECK(!question().number && reply(shorter.number, 0).outcome == Outcome::Stale, "the army has the prison that kept them: nothing is left to ask");
	lost(first, FALSE);
	SectorInfo[first].uiNumberOfPrisonersOfWar[PRISONER_REGULAR] = SectorInfo[first].uiNumberOfPrisonersOfWar[PRISONER_ELITE] = 0;
	const std::vector<std::pair<INT16, STR16>> spot{{first, L"First"}, {-1, L"Here"}};
	CHECK(AskDedicatedCoopPrisonersWhereTo(L"Where to?", spot, captured, 9, 1), "one prison, or on the spot");
	asked = question();
	told.clear();
	CHECK(reply(asked.number, 1).outcome == Outcome::Applied && !held(first, PRISONER_REGULAR) && !held(first, PRISONER_ELITE) && !told.empty(),
		"questioned on the spot: the players read what came of it");
	InstallDedicatedServerOptions(DedicatedServerOptions{});
	CHECK(!AskDedicatedCoopPrisonersWhereTo(L"Where to?", prisons, captured, 9, 1), "single player asks in its own box");
	InstallDedicatedServerOptions(options);

	// Whether to train more militia.
	auto& sector = SectorInfo[SECTOR(9, 1)];
	const auto finished = [&]
	{
		for (TacticalActor* const merc : {&teacher, &pupil}) merc->assignment().current() = TRAIN_TOWN;
		AskDedicatedCoopNextMilitiaTraining(9, 1);
		for (TacticalActor* const merc : {&teacher, &pupil}) merc->assignment().current() = NO_ASSIGNMENT;
		sector.fMilitiaTrainingPaid = FALSE;
	};
	finished();
	asked = question();
	CHECK(asked.number && asked.choices.empty() && asked.text.find(L"750") != std::wstring::npos, "stock's question with the price");
	CHECK(reply(asked.number, 0).outcome == Outcome::Applied && !question().number && now(teacher) == NO_ASSIGNMENT, "a NO leaves it at that");
	finished();
	asked = question();
	map.strategic = false;
	CHECK(asked.number && !question().number && reply(asked.number, 1).outcome == Outcome::NotNow, "in a battle no box about militia is in the way");
	map.strategic = true;
	CHECK(question().number == asked.number, "it is back on the map");
	map.strategic = false;
	CHECK(reply(asked.number, 0).outcome == Outcome::Applied, "a NO is good at any time");
	map.strategic = true;
	CHECK(!question().number, "and it is the last word");
	finished();
	asked = question();
	LaptopSaveInfo.iCurrentBalance = 100;
	const Answer poor = reply(asked.number, 1);
	CHECK(poor.outcome == Outcome::Refused && !poor.text.empty() && now(teacher) == NO_ASSIGNMENT && LaptopSaveInfo.iCurrentBalance == 100,
		"a YES without the money says so and takes none");
	LaptopSaveInfo.iCurrentBalance = 5000;
	finished();
	restarted();
	asked = question();
	sector.fMilitiaTrainingPaid = TRUE; // another player's order paid in the meantime
	CHECK(asked.number && reply(asked.number, 1).outcome == Outcome::Applied && now(teacher) == TRAIN_TOWN && now(pupil) == TRAIN_TOWN &&
		LaptopSaveInfo.iCurrentBalance == 5000, "a YES puts the same trainers back to it, and nobody pays twice");
	finished();
	gTownLoyalty[OMERTA].ubRating = 5;
	told.clear();
	CHECK(!question().number && told.size() == 1 && told[0].priority == MSG_INTERFACE, "a town that no longer trusts them: the players read why, once");
	(void)question();
	CHECK(told.size() == 1, "and it is not asked again");
	ForgetDedicatedCoopAssignQuestions();
	gTownLoyalty[OMERTA].ubRating = 50;

	// In a won sector stock opens the same menu over whoever stands there.
	const auto enlist = [&]
	{
		for (TacticalActor* const merc : {&teacher, &pupil})
		{
			(void)RemoveCharacterFromSquads(merc);
			CHECK(AddCharacterToSquad(merc, FIRST_SQUAD) && merc->assignment().current() == FIRST_SQUAD, "back in the squad");
		}
	};
	for (TacticalActor* const merc : {&teacher, &pupil})
	{
		merc->roster().inSector() = TRUE;
		merc->position().gridNo() = NOWHERE;
		merc->assignment().current() = NO_ASSIGNMENT;
	}
	enlist();
	SetJa2TacticalWorldSector(9, 1, 0); NotifyJa2TacticalWorldLoaded(41);
	map.strategic = false; map.tactical = true; map.securedSector = 1;
	map.mercs = {GetJa2TacticalEntityId(teacher)};
	const auto here = menuOf(teacher);
	CHECK(listed(here, ASSIGN_MENU_TRAIN) && listed(here, ASSIGN_MENU_FACILITY) && listed(here, ASSIGN_MENU_EXPLORATION) &&
		boxOf(here, Box::Facility).lines.size() == 3, "stock's whole menu in the sector");
	CHECK(order(teacher, Work::Exploration).outcome == Outcome::Applied && now(teacher) == EXPLORATION, "and it is obeyed");
	enlist();
	CHECK(order(teacher, Work::Doctor).outcome == Outcome::Applied && now(teacher) == DOCTOR, "a doctor at work where they stand");
	const Answer notYours = order(pupil, Work::Exploration);
	CHECK(notYours.outcome == Outcome::Refused && notYours.text.find(L"belongs to another player.") != std::wstring::npos &&
		now(pupil) == FIRST_SQUAD, "the other player's merc stays with them");
	const CoopSession::PeerIdentity other{7};
	map.owners = {{GetJa2TacticalEntityId(pupil), other}};
	CHECK(order(pupil, Work::Exploration).text.find(L" belongs to " + DedicatedCoopPlayerName(other) + L".") != std::wstring::npos &&
		!DedicatedCoopPlayerName(other).empty(), "and the refusal names them when the server knows who it is");
	map.owners.clear();
	gTacticalStatus.fAutoBandageMode = TRUE;
	const Answer bandaging = order(teacher, Work::Exploration);
	gTacticalStatus.fAutoBandageMode = FALSE;
	CHECK(bandaging.outcome == Outcome::NotNow && !bandaging.text.empty() && now(teacher) == DOCTOR,
		"nobody gets other work while the squad gives first aid by itself");
	pupil.assignment().current() = FORTIFICATION;
	pupil.animationPlayback().state() = WKAEUP_FROM_SLEEP; // this fixture has no animations to change
	CHECK(order(pupil, Work::Exploration).outcome == Outcome::Applied && now(pupil) == EXPLORATION, "whoever is at work anybody may send elsewhere");
	enlist();
	map.securedSector = 0;
	CHECK(menuOf(teacher).boxes.empty() && order(teacher, Work::Exploration).outcome == Outcome::NotNow && now(teacher) == FIRST_SQUAD,
		"not while enemies may be about");
	// The map opened over the sector has the menu for whoever stands elsewhere, also then.
	pupil.roster().inSector() = FALSE;
	pupil.deployment().setSector(10, 1, 0);
	CHECK(!menuOf(pupil).boxes.empty() && menuOf(teacher).boxes.empty(), "the battle is no matter to somebody elsewhere");
	CHECK(order(pupil, Work::Exploration).outcome == Outcome::Stale && now(pupil) == FIRST_SQUAD, "a click from before they went there");
	wanted.x = 10;
	CHECK(send().outcome == Outcome::Applied && now(pupil) == EXPLORATION, "they do it there");
	pupil.deployment().setSector(9, 1, 0);
	pupil.roster().inSector() = TRUE;
	map.securedSector = 1;
	finished();
	enlist();
	map.securedSector = 0;
	CHECK(!question().number, "militia wait until the battle is over");
	SetJa2TacticalWorldSector(10, 1, 0);
	CHECK(!question().number, "also about another sector: no box is in the way");
	map.securedSector = 1;
	asked = question();
	CHECK(asked.number != 0, "and are asked about there, too, once it is won");
	map.securedSector = 0;
	CHECK(reply(asked.number, 1).outcome == Outcome::NotNow && now(teacher) == FIRST_SQUAD, "a late YES waits as well");
	map.securedSector = 1;
	SetJa2TacticalWorldSector(9, 1, 0);
	SetDedicatedCoopSectorExitBusy(true);
	CHECK(reply(asked.number, 1).outcome == Outcome::NotNow && order(teacher, Work::Exploration).outcome == Outcome::NotNow &&
		now(teacher) == FIRST_SQUAD, "nor does anybody begin while others are on the way out");
	SetDedicatedCoopSectorExitBusy(false);
	gTacticalStatus.fAutoBandageMode = TRUE;
	CHECK(!question().number && reply(asked.number, 1).outcome == Outcome::NotNow && now(teacher) == FIRST_SQUAD,
		"nor do they start again while the squad gives first aid by itself");
	gTacticalStatus.fAutoBandageMode = FALSE;
	CHECK(question().number == asked.number, "the question is back when that is done");
	sector.fMilitiaTrainingPaid = TRUE;
	CHECK(reply(asked.number, 1).outcome == Outcome::Applied && now(teacher) == TRAIN_TOWN && now(pupil) == TRAIN_TOWN,
		"in their own sector the trainers go on at once");
	for (TacticalActor* const merc : {&teacher, &pupil}) merc->roster().inSector() = FALSE;
	map.tactical = false; map.strategic = true; map.securedSector = 0; map.mercs.clear();
	NotifyJa2TacticalWorldUnloaded(); SetJa2TacticalWorldSector(0, 0, -1);

	// The Vehicle line: no car, one nobody bought, one of the team's, and a full one.
	const auto rides = [&](const CoopSession::CoopAssignMenu& menu, unsigned place, Shade shade, INT32 vehicle)
	{
		const auto line = mainLine(menu, place);
		const auto box = boxOf(menu, Box::Vehicle);
		return line.place == place && line.act == Act::Open && line.opens < menu.boxes.size() &&
			menu.boxes[line.opens].kind == Box::Vehicle && box.lines.size() == 2 && box.lines[0].work == Work::BoardVehicle &&
			box.lines[0].a == vehicle && box.lines[0].shade == shade && box.lines[0].text == L"Hummer" && box.lines[1].act == Act::Close;
	};
	SetProfileName(gNewVehicle[HUMMER].NewVehicleStrings, L"Hummer");
	gNewVehicle[HUMMER].iNewSeatingCapacities = 2; gNewVehicle[HUMMER].iNewMvtTypes = 1; gNewVehicle[HUMMER].VehicleSeats[0].fDriver = TRUE;
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{4};
	// The game's map array exists whether or not a sector is loaded.
	std::vector<MAP_ELEMENT> tiles(static_cast<std::size_t>(WORLD_MAX));
	gpWorldLevelData = tiles.data();
	InitAllVehicles();
	CHECK(!listed(menuOf(teacher), ASSIGN_MENU_VEHICLE), "without a car the menu has no such line");
	SetFactFalse(FACT_OK_USE_HUMMER);
	const INT32 hummer = AddVehicleToList(9, 1, 0, HUMMER);
	CHECK(hummer >= 0 && !listed(menuOf(teacher), ASSIGN_MENU_VEHICLE), "nor with one that is not the team's");
	SetFactTrue(FACT_OK_USE_HUMMER);
	if (failures) return 1;
	CHECK(rides(menuOf(teacher), ASSIGN_MENU_VEHICLE, Shade::Green, hummer), "the bought one is in stock's box");
	Answer boards = order(teacher, Work::BoardVehicle, static_cast<unsigned>(hummer));
	CHECK(boards.outcome == Outcome::Refused && !boards.text.empty() && CoopSession::CoopAssignAskOf(boards.detail) == Ask::None,
		"a car nobody has seen yet can't be boarded from the map, and says so");
	auto& body = *repository.resolve(4);
	body.identity().id() = SoldierID{4}; body.identity().incarnation() = 105; body.identity().profile() = HUMMER;
	body.roster().active() = TRUE; body.roster().team() = OUR_TEAM;
	body.status().flags() |= SOLDIER_VEHICLE; body.vehicleState().tacticalVehicleId() = static_cast<INT8>(hummer);
	body.deployment().setSector(9, 1, 0); body.vitals().health() = body.vitals().maximumHealth() = 100;
	CHECK(AdoptJa2TacticalEntity(body), "its body");
	CHECK(order(teacher, Work::BoardVehicle, static_cast<unsigned>(hummer)).outcome == Outcome::Applied &&
		now(teacher) == VEHICLE && teacher.deployment().vehicleId() == hummer, "a click on it gets the merc in");
	pupil.employment().mercenaryType() = MERC_TYPE__EPC;
	CHECK(rides(menuOf(pupil), EPC_MENU_VEHICLE, Shade::Green, hummer), "whom they escort may ride too");
	gNewVehicle[HUMMER].iNewSeatingCapacities = 1;
	CHECK(rides(menuOf(pupil), EPC_MENU_VEHICLE, Shade::Yellow, hummer), "a full car is yellow");
	boards = order(pupil, Work::BoardVehicle, static_cast<unsigned>(hummer));
	CHECK(boards.outcome == Outcome::Refused && boards.text.find(L"Hummer") != std::wstring::npos && now(pupil) != VEHICLE,
		"a full one says so in stock's words");
	CHECK(order(pupil, Work::BoardVehicle, 200).outcome == Outcome::Refused, "and there is no such vehicle");
	gpWorldLevelData = nullptr;

	ForgetDedicatedCoopAssignQuestions();
	history.stop();
	std::puts(failures ? "native co-op assignments: FAIL" : "native co-op assignments: PASS");
	return failures ? 1 : 0;
}

// The co-op server's answers to what an NPC asks, and the line both players read.
int TestNativePrompts()
{
	MessageHistory history;
	if (!history.start()) return 1;

	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	auto& npc = *repository.resolve(263);
	npc.identity().id() = SoldierID{263}; npc.identity().incarnation() = 72;
	npc.identity().profile() = DARYL; npc.identity().bodyType() = REGMALE;
	npc.roster().active() = npc.roster().inSector() = TRUE; npc.roster().team() = CIV_TEAM;
	npc.vitals().health() = npc.vitals().maximumHealth() = 100;
	npc.position().gridNo() = 120; npc.position().direction() = SOUTH;
	CHECK(AdoptJa2TacticalEntity(npc) && SetDialogueDestinationSoldier(GetJa2TacticalEntityId(npc)),
		"the NPC who asks is the native conversation partner");
	if (failures) return 1;
	SetProfileName(gMercProfiles[DARYL].zNickname, L"Daryl");
	SetProfileName(gMercProfiles[DARREN].zNickname, L"Darren");
	SetProfileName(gMercProfiles[SERGEANT].zNickname, L"Sergeant");
	SetProfileName(gMercProfiles[SERGEANT].zName, L"Sergeant Krott");

	const auto answerTo = [](MSGBOX_CALLBACK callback, UINT32 flags, const CHAR16* text)
	{ told.clear(); return AnswerDedicatedCoopNativePrompt(callback, flags, text); };
	const auto ask = [&answerTo](UINT16 type, const CHAR16* text)
	{ gusDialogueMessageBoxType = type; return answerTo(&DialogueMessageBoxCallBack, MSG_BOX_FLAG_YESNO, text); };
	const auto toldOnce = [](const CHAR16* text)
	{
		return told.size() == 1 && told[0].text == text && told[0].color == FONT_MCOLOR_LTYELLOW &&
			told[0].priority == MSG_INTERFACE;
	};

	CHECK(ask(NPC_ACTION_PROMPT_PLAYER_TO_LIE, L"Is it true?") == MSG_BOX_RETURN_NO &&
		toldOnce(L"Not possible in co-op yet, so the server said no to Daryl: \"Is it true?\""),
		"what co-op cannot do is declined and both players read it once");
	// What the players answer: the box stays open with the clock stopped, and the
	// answer is the value stock's own button gives it.
	npc.identity().profile() = SERGEANT;
	const UINT16 asked[] = {
		NPC_ACTION_ASK_ABOUT_ESCORTING_EPC, NPC_ACTION_ASK_ABOUT_PAYING_RPC,
		NPC_ACTION_ASK_ABOUT_PAYING_RPC_WITH_DAILY_SALARY, NPC_ACTION_REDUCE_CONRAD_SALARY_CONDITIONS,
		NPC_ACTION_BUY_LEATHER_KEVLAR_VEST, NPC_ACTION_MEDICAL_REQUESTOR, NPC_ACTION_MEDICAL_REQUESTOR_2,
		NPC_ACTION_KROTT_REQUESTOR, NPC_ACTION_DARREN_REQUESTOR, NPC_ACTION_FIGHT_AGAIN_REQUESTOR,
		NPC_ACTION_TRIGGER_MARRY_DARYL_PROMPT, NPC_ACTION_BUY_VEHICLE_REQUESTOR, NPC_ACTION_WALDO_REPAIR_REQUESTOR,
		JA25_NPC_ACTION_WALDO_REPAIR_REQUESTOR};
	using Answer = DedicatedCoopNpcAnswerResult;
	std::uint32_t last = 0;
	for (const UINT16 type : asked)
	{
		const bool yes = (last & 1) == 0, paused = (last & 2) != 0;
		if (paused) PauseGame(); else UnPauseGame();
		gMsgBox.bHandled = 0;
		gfInMsgBox = TRUE;
		CHECK(!DedicatedCoopNpcQuestionPending() && ask(type, L"Spare Sergeant?") == 0 && told.empty() &&
			!DedicatedCoopNativePromptFailure(), "the box waits for the players and nothing is said for them");
		const auto* const question = DedicatedCoopNpcQuestion();
		CHECK(DedicatedCoopNpcQuestionPending() && question && question->question == last + 1 && question->npcProfile == SERGEANT &&
			question->npc == GetJa2TacticalEntityId(npc) && question->quoteLength == 15 && question->quote[0] == u'S' &&
			question->quote[14] == u'?' && CoopSession::ValidCoopConversation(*question),
			"both players get stock's own words and who asks");
		if (!question) return 1;
		last = question->question;
		CHECK(GamePaused() && !HoldDedicatedCoopNpcQuestionPause(), "the clock stands still");
		UnPauseGame();
		CHECK(HoldDedicatedCoopNpcQuestionPause() && GamePaused(), "also when the frame gave the pause up");
		CHECK(AnswerDedicatedCoopNpcQuestion(last + 1, yes) == Answer::StaleQuestion && gMsgBox.bHandled == 0 &&
			DedicatedCoopNpcQuestionPending(), "an answer to another question changes nothing");
		CHECK(AnswerDedicatedCoopNpcQuestion(last, yes) == Answer::Applied &&
			gMsgBox.bHandled == (yes ? MSG_BOX_RETURN_YES : MSG_BOX_RETURN_NO) && !DedicatedCoopNpcQuestionPending() && !GamePaused(),
			"an answer is the click, and the clock runs again");
		gMsgBox.bHandled = 0;
		CHECK(AnswerDedicatedCoopNpcQuestion(last, yes) == Answer::NotPending && gMsgBox.bHandled == 0, "the second player's comes too late");
	}
	PauseGame();
	CHECK(ask(NPC_ACTION_MEDICAL_REQUESTOR, L"Pay $400?") == 0 && !HoldDedicatedCoopNpcQuestionPause() &&
		AnswerDedicatedCoopNpcQuestion(++last, false) == Answer::Applied && GamePaused(), "a clock that stood still before stays so");
	UnPauseGame();
	CHECK(ask(NPC_ACTION_MEDICAL_REQUESTOR, std::wstring(400, L'x').c_str()) == 0 && DedicatedCoopNpcQuestion() &&
		DedicatedCoopNpcQuestion()->quoteLength == CoopSession::CoopConversationQuoteUnits, "a very long question is cut");
	gfInMsgBox = FALSE;
	CHECK(AnswerDedicatedCoopNpcQuestion(++last, true) == Answer::BoxGone && !DedicatedCoopNpcQuestionPending() && !GamePaused(),
		"a box that is gone holds nobody up");
	npc.identity().profile() = DARREN;
	const UINT16 declined[] = {
		NPC_ACTION_PROMPT_PLAYER_TO_LIE};
	for (const UINT16 type : declined)
		CHECK(ask(type, L"You want to drive?") == MSG_BOX_RETURN_NO &&
			toldOnce(L"Not possible in co-op yet, so the server said no to Darren: \"You want to drive?\""),
			"every declined request names the person and what they asked, once");
	SetDialogueDestinationSoldier(TacticalEntityId{});
	CHECK(ask(NPC_ACTION_PROMPT_PLAYER_TO_LIE, L"You want to drive?") == MSG_BOX_RETURN_NO &&
		toldOnce(L"Not possible in co-op yet, so the server said no: \"You want to drive?\""),
		"a request from somebody unknown still gives the line");
	CHECK(ask(NPC_ACTION_ASK_ABOUT_PAYING_RPC, L"Hire somebody?") == MSG_BOX_RETURN_NO && !DedicatedCoopNpcQuestionPending(),
		"and nobody can be asked for them");

	CHECK(answerTo(nullptr, MSG_BOX_FLAG_OK, L"137 militia have disbanded, 100% sure.") == MSG_BOX_RETURN_OK &&
		toldOnce(L"137 militia have disbanded, 100% sure.") &&
		answerTo(&MapScreenDefaultOkBoxCallback, MSG_BOX_FLAG_OK, L"A notice.") == MSG_BOX_RETURN_OK && toldOnce(L"A notice."),
		"both players read a notice in its own words, once");
	CHECK(answerTo(nullptr, MSG_BOX_FLAG_OK, nullptr) == MSG_BOX_RETURN_OK && told.empty() &&
		answerTo(nullptr, MSG_BOX_FLAG_OK, L"") == MSG_BOX_RETURN_OK && told.empty(), "an empty notice gives no line");
	CHECK(answerTo(&MineSpottedMessageBoxCallBack, MSG_BOX_FLAG_YESNO, L"Place a blue flag?") == MSG_BOX_RETURN_YES &&
		told.empty(), "a box answered yes gives no line");
	CHECK(!DedicatedCoopNativePromptFailure(), "every box so far had an answer");

	gusDialogueMessageBoxType = NPC_ACTION_PROMPT_PLAYER_TO_LIE;
	CHECK(answerTo(&DialogueMessageBoxCallBack, MSG_BOX_FLAG_YESNOLIE, L"Yes, no or lie?") == MSG_BOX_RETURN_NO &&
		toldOnce(L"Not possible in co-op yet, so the server said no: \"Yes, no or lie?\""), "the queen's prisoner says no and does not lie");

	// Boxes nobody has thought of: the answer that agrees to nothing, and a line.
	const MSGBOX_CALLBACK unknown = [](UINT8) {};
	const auto saidNo = L"Not possible in co-op yet, so the server said no: \"Sell it?\"";
	for (const UINT32 flags : {UINT32(MSG_BOX_FLAG_YESNO), UINT32(MSG_BOX_FLAG_YESNOCONTRACT), UINT32(MSG_BOX_FLAG_YESNOLIE),
		UINT32(MSG_BOX_FLAG_INPUTBOX), UINT32(MSG_BOX_FLAG_GENERIC_TWO_BUTTONS), UINT32(MSG_BOX_FLAG_GENERICCONTRACT)})
		CHECK(answerTo(unknown, flags, L"Sell it?") == MSG_BOX_RETURN_NO && toldOnce(saidNo), "an unknown question is declined in words");
	for (const UINT32 flags : {UINT32(MSG_BOX_FLAG_FOUR_NUMBERED_BUTTONS), UINT32(MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS),
		UINT32(MSG_BOX_FLAG_GENERIC_EIGHT_BUTTONS), UINT32(MSG_BOX_FLAG_GENERIC_SIXTEEN_BUTTONS)})
		CHECK(answerTo(unknown, flags, L"Which one?") == 99 &&
			toldOnce(L"Not possible in co-op yet, so the server chose nothing: \"Which one?\""), "a menu is left as with Escape");
	CHECK(answerTo(unknown, MSG_BOX_FLAG_OK, L"Bloodcats!") == MSG_BOX_RETURN_OK && toldOnce(L"Bloodcats!") &&
		answerTo(unknown, MSG_BOX_FLAG_CONTINUESTOP, L"You meet somebody.") == MSG_BOX_RETURN_OK && toldOnce(L"You meet somebody.") &&
		answerTo(unknown, MSG_BOX_FLAG_OKCONTRACT, L"A notice.") == MSG_BOX_RETURN_OK && toldOnce(L"A notice."),
		"what only tells something is read and closed");
	CHECK(answerTo(unknown, MSG_BOX_FLAG_OKSKIP, L"Meanwhile...") == MSG_BOX_RETURN_NO, "a scene nobody can watch is skipped");
	CHECK(answerTo(unknown, MSG_BOX_FLAG_OK | MSG_BOX_FLAG_DROPDOWN_1, L"What about the 3 prisoners?") == MSG_BOX_RETURN_OK && told.empty(),
		"a list keeps its first entry and stock says the rest");
	CHECK(!DedicatedCoopNativePromptFailure(), "none of them stops the server");

	// A box whose answer only opens it again: named, and only when the clock stands still.
	RestoreJa2CampaignClock(3 * 86400, 3 * 86400);
	for (unsigned times = 0; times < 150; ++times)
	{
		RestoreJa2CampaignClock(3 * 86400 + times, 3 * 86400);
		(void)answerTo(unknown, MSG_BOX_FLAG_YESNO, L"Again?");
	}
	CHECK(!DedicatedCoopNativePromptFailure(), "often in a campaign is no loop");
	unsigned answered = 0;
	while (answered < 200 && answerTo(unknown, MSG_BOX_FLAG_YESNO, L"Once more?") == MSG_BOX_RETURN_NO) ++answered;
	const char* const failure = DedicatedCoopNativePromptFailure();
	CHECK(answered >= 99 && answered <= 100 && failure && std::strstr(failure, "keeps coming back") && std::strstr(failure, "Once more?"),
		"a box that never goes away stops the server by name");

	// Screens nobody could leave on a server; single player opens them as ever.
	InstallDedicatedServerOptions(DedicatedServerOptions{});
	told.clear();
	CHECK(!RefuseDedicatedCoopScreen(SHOPKEEPER_SCREEN) && !RefuseDedicatedCoopScreen(SEX_SCREEN) && told.empty(),
		"single player opens every screen");
	DedicatedServerOptions coop; coop.enabled = true; coop.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(coop);
	CHECK(RefuseDedicatedCoopScreen(SHOPKEEPER_SCREEN) && told.empty(), "the server has no trade screen of its own");
	const UINT32 before = GetWorldTotalSeconds();
	CHECK(RefuseDedicatedCoopScreen(SEX_SCREEN) && GetWorldTotalSeconds() >= before + 5 * 60 && GetWorldTotalSeconds() < before + 25 * 60,
		"the scene is skipped and its time passes");
	const UINT32 after = GetWorldTotalSeconds();
	CHECK(RefuseDedicatedCoopScreen(MINIGAME_SCREEN) && RefuseDedicatedCoopScreen(OPTIONS_SCREEN) &&
		RefuseDedicatedCoopScreen(SAVE_LOAD_SCREEN) && !RefuseDedicatedCoopScreen(GAME_SCREEN) &&
		!RefuseDedicatedCoopScreen(MAP_SCREEN) && !RefuseDedicatedCoopScreen(MSG_BOX_SCREEN) && GetWorldTotalSeconds() == after,
		"the campaign's own screens open as before");

	// A merc sent to talk arrives while somebody else's talk is on: that one goes
	// on, and the players read why this one does not begin.
	NotifyJa2TacticalWorldLoaded(43);
	is_networked = false;
	auto& merc = *repository.resolve(0);
	merc.identity().id() = SoldierID{0}; merc.identity().incarnation() = 101; merc.identity().profile() = 21;
	merc.identity().bodyType() = REGMALE;
	merc.roster().active() = merc.roster().inSector() = TRUE; merc.roster().team() = OUR_TEAM;
	merc.vitals().health() = merc.vitals().maximumHealth() = 100;
	merc.position().gridNo() = 121; merc.position().direction() = SOUTH;
	SetProfileName(merc.identity().name(), L"Barry");
	CHECK(AdoptJa2TacticalEntity(merc), "native merc adopted");
	merc.position().direction() = NUM_WORLD_DIRECTIONS; // no pose to settle into: there are no pictures here
	const auto arrives = [&]
	{
		merc.pendingAction().action() = MERC_TALK;
		merc.pendingAction().primaryData() = npc.identity().id().i;
		merc.runtime().pendingAction.targetIncarnation = npc.identity().incarnation();
		told.clear();
		return TryCompletePendingConversationCommand(merc) && merc.pendingAction().action() == NO_PENDING_ACTION;
	};
	gfInTalkPanel = TRUE;
	CHECK(arrives() && gfInTalkPanel && !DedicatedCoopConversationStarting() &&
		toldOnce(L"Barry does not talk now: another talk is still going on."), "an open talk goes on, and both players read why this one waits");
	gfInTalkPanel = FALSE;

	ReleaseJa2TacticalEntity(merc);
	ReleaseJa2TacticalEntity(npc);
	history.stop();
	std::puts(failures ? "native co-op prompts: FAIL" : "native co-op prompts: PASS");
	return failures ? 1 : 0;
}

// The chapter Speech as one player gets it from the server.
struct SpeechPages
{
	explicit SpeechPages(std::uint8_t player) { view.player[0] = player; view.tactical = true; }
	void look()
	{
		WriteDedicatedCoopSpeech(view, book);
		CoopSession::TransportPeer line; line.value = 1;
		book.flush(line, 1, [this](const std::uint8_t* bytes, std::size_t size) {
			CoopSession::CoopBookPage page;
			if (CoopSession::DecodeCoopBookPage(bytes, size, page)) pages[page.number] = page.bytes;
			return true;
		});
	}
	CoopSession::CoopSpeechHead head() const
	{
		CoopSession::CoopSpeechHead head;
		(void)CoopSession::ReadCoopSpeechHead(pages[CoopSession::CoopSpeechHeadPage], head);
		return head;
	}
	CoopSession::CoopSpokenLine line(std::uint32_t number) const
	{
		CoopSession::CoopSpokenLine line;
		if (!CoopSession::ReadCoopSpokenLine(pages[CoopSession::CoopSpeechPageOf(number)], line) || line.number != number) return {};
		return line;
	}
	CoopSession::CoopBookOutcome end(std::uint32_t number) const
	{
		CoopSession::CoopBookOrder order; CoopSession::CoopBookWriter bytes;
		CoopSession::WriteCoopEndLine(number, bytes);
		order.kind = CoopSession::CoopEndLineOrder; order.bytes = bytes.bytes();
		return RunDedicatedCoopEndLine(view, order).outcome;
	}
	CoopSession::CoopBookAnswer talk(TacticalEntityId merc, TacticalEntityId teammate) const
	{
		CoopSession::CoopBookOrder order; CoopSession::CoopBookWriter bytes;
		CoopSession::WriteCoopTalkToTeammate(merc, teammate, bytes);
		order.kind = CoopSession::CoopTalkToTeammateOrder; order.bytes = bytes.bytes();
		return RunDedicatedCoopTalkToTeammate(view, order);
	}
	CoopSession::CoopBookOutcome mute(TacticalEntityId merc, bool quiet) const
	{
		CoopSession::CoopBookOrder order; CoopSession::CoopBookWriter bytes;
		CoopSession::WriteCoopMuteMerc(merc, quiet, bytes);
		order.kind = CoopSession::CoopMuteMercOrder; order.bytes = bytes.bytes();
		return RunDedicatedCoopMuteMerc(view, order).outcome;
	}
	std::vector<TacticalEntityId> muted() const
	{
		std::vector<TacticalEntityId> mercs;
		(void)CoopSession::ReadCoopMutedMercs(pages[CoopSession::CoopSpeechMutedPage], mercs);
		return mercs;
	}
	CoopSession::CoopBookView view;
	CoopSession::CoopBookPublisher book;
	std::array<std::vector<std::uint8_t>, 256> pages;
};

// What stock says on a dedicated server reaches the players, and a merc talks to people without a name.
int TestSpeech()
{
	MessageHistory history;
	if (!history.start()) return 1;
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	SetJa2TacticalWorldSector(9, 1, 0); NotifyJa2TacticalWorldLoaded(41);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM; is_networked = is_client = is_server = false;
	gusSelectedSoldier = NOBODY;
	for (auto& team : gTacticalStatus.Team) { team.bFirstID = SoldierID{1}; team.bLastID = SoldierID{0}; }
	gTacticalStatus.Team[OUR_TEAM].bFirstID = gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{0};

	auto& merc = *repository.resolve(0);
	merc.identity().id() = SoldierID{0}; merc.identity().incarnation() = 101; merc.identity().profile() = 21;
	merc.identity().bodyType() = REGMALE; merc.roster().active() = merc.roster().inSector() = TRUE;
	merc.roster().team() = OUR_TEAM; merc.roster().side() = 0;
	merc.deployment().setSector(9, 1, 0); merc.position().gridNo() = 80 * WORLD_COLS + 80;
	merc.vitals().health() = 71; merc.vitals().maximumHealth() = 88;
	merc.vitals().breath() = 60; merc.vitals().maximumBreath() = 90;
	merc.actionPoints().current() = 50;
	SetProfileName(merc.identity().name(), L"Scully");
	gMercProfiles[21].ubFaceIndex = 21;
	CHECK(AdoptJa2TacticalEntity(merc), "native merc adopted");
	auto& person = *repository.resolve(200);
	person.identity().id() = SoldierID{200}; person.identity().incarnation() = 9; person.identity().profile() = NO_PROFILE;
	person.identity().bodyType() = FATCIV; person.roster().active() = person.roster().inSector() = TRUE;
	person.roster().team() = CIV_TEAM; person.roster().side() = 0; person.aiBehavior().neutral() = TRUE;
	person.awareness().visibility() = TRUE; person.animationPlayback().state() = STANDING;
	person.deployment().setSector(9, 1, 0); person.position().gridNo() = 80 * WORLD_COLS + 84;
	person.vitals().health() = person.vitals().maximumHealth() = 40;
	CHECK(AdoptJa2TacticalEntity(person), "native townsman adopted");
	if (failures) return 1;
	const TacticalEntityId mercId = GetJa2TacticalEntityId(merc), personId = GetJa2TacticalEntityId(person);

	// The lines.
	CHECK(VoicesPlayElsewhere(), "a dedicated server plays no voices");
	SpeechPages one{1}, two{2};
	one.look();
	SpokenLineStarted(DIALOGUE_TACTICAL_UI, 3, 21, &merc, L"Nobody listens yet.", 1500);
	one.look();
	CHECK(!one.head().newest, "nothing is told while nobody serves the players");
	BindDedicatedCoopSpeech();
	(void)NoteVoiceElsewhere("SPEECH\\not_there.wav", TRUE);
	SpokenLineStarted(DIALOGUE_TACTICAL_UI, 3, 21, &merc, L"Hello.", 1500);
	one.look(); two.look();
	auto line = one.line(1);
	CHECK(one.head().newest == 1 && two.line(1).text == line.text && line.text == L"\"Hello.\"", "both players get the same line");
	CHECK(line.kind == CoopSession::CoopLineKind::Merc && line.name == L"Scully" && line.speaker == mercId && line.profile == 21 &&
		line.milliseconds == 1500 && line.voices.empty(), "with the speaker and the time, and no voice file that is not there");
	CHECK(line.here && line.life == 71 && line.lifeMax == 88 && line.breath == 60 && line.breathMax == 90 && line.place.empty() &&
		line.face.family == 1 && line.face.index == 21, "and their face and bars");
	CHECK(one.end(1) == CoopSession::CoopBookOutcome::Applied && one.end(7) == CoopSession::CoopBookOutcome::Applied,
		"one player ends the line for themselves");
	SpokenLineEnded(5, TRUE);
	one.look();
	CHECK(!one.head().cut(1), "another face's end is not this line's");
	SpokenLineEnded(3, TRUE);
	one.look(); two.look();
	CHECK(one.head().cut(1) && two.head().cut(1), "a line that is broken off stops everywhere");
	SpokenLineStarted(DIALOGUE_SHOPKEEPER_UI, 4, 57, nullptr, L"What do you want?", 900);
	SpokenLineStarted(DIALOGUE_CONTACTPAGE_UI, 4, 22, nullptr, L"This is me.", 900);
	one.look();
	CHECK(one.head().newest == 2 && one.line(2).kind == CoopSession::CoopLineKind::Shop && one.line(2).text == L"\"What do you want?\"",
		"a dealer's words go to whoever trades; the laptop has pages of its own");
	CHECK(one.end(2) == CoopSession::CoopBookOutcome::Applied, "nobody trades here, so nobody hurries the dealer");
	SpokenLineEnded(4, FALSE);
	SpokenBoxShown(&person, L"\"Good day.\"", 2000, 30);
	one.look();
	line = one.line(3);
	CHECK(line.kind == CoopSession::CoopLineKind::Box && line.speaker == personId && line.text == L"\"Good day.\"" &&
		line.grid == person.position().gridNo() && line.raise == 30, "a box stands over whoever says it");
	SpokenBoxEnded(FALSE);
	one.look();
	CHECK(!one.head().cut(3), "a box that ran out was not broken off");
	SpokenLineStarted(DIALOGUE_EXTERNAL_NPC_UI, 3, 21, nullptr, L"I am at the airport.", 900);
	one.look();
	line = one.line(4);
	CHECK(line.kind == CoopSession::CoopLineKind::Outside && line.here && line.speaker == mercId && line.life == 71 &&
		line.name == L"Scully", "whoever speaks from elsewhere has bars too, when stock knows them");
	SpokenLineEnded(3, FALSE);
	SpokenLineStarted(DIALOGUE_EXTERNAL_NPC_UI, 3, 57, nullptr, L"I am nowhere.", 900);
	one.look();
	line = one.line(5);
	CHECK(line.kind == CoopSession::CoopLineKind::Outside && !line.here && !line.speaker.valid() && line.profile == 57,
		"and somebody who is nowhere has none");
	SpokenLineEnded(3, FALSE);

	// Stock's mute button.
	CHECK(one.mute(mercId, true) == CoopSession::CoopBookOutcome::Refused && !(merc.status().flags() & SOLDIER_MUTE),
		"nobody silences another player's merc");
	one.view.mercs = {mercId};
	told.clear();
	CHECK(one.mute(mercId, true) == CoopSession::CoopBookOutcome::Applied && (merc.status().flags() & SOLDIER_MUTE) && told.size() == 1,
		"a player silences their own, and stock says so");
	one.look();
	CHECK(one.muted() == std::vector<TacticalEntityId>{mercId}, "every client knows who is silent");
	CHECK(one.mute(mercId, true) == CoopSession::CoopBookOutcome::Applied && told.size() == 1 &&
		one.mute(mercId, false) == CoopSession::CoopBookOutcome::Applied && !(merc.status().flags() & SOLDIER_MUTE), "and lets them speak again");
	UnbindDedicatedCoopSpeech();

	// A merc's answer about their contract: the words stay, the map screen's lock does not.
	DialogueQueueSummary queued{};
	EmptyDialogueQueue();
	const auto lock = [](UINT32 on) { (void)SpecialCharacterDialogueEvent(DIALOGUE_SPECIAL_EVENT_LOCK_INTERFACE, on, MAP_SCREEN, 0, 0, 0); };
	lock(0);
	lock(1);
	(void)CharacterDialogue(21, QUOTE_ACCEPT_CONTRACT_RENEWAL, 3, DIALOGUE_TACTICAL_UI, TRUE, FALSE);
	lock(0);
	CHECK(DialogueQueueLength() == 4, "stock queues the answer between two locks");
	KeepDialogueQueueWords(1);
	CHECK(DialogueQueueLength() == 2 && SummarizeDialogueQueue(&queued) &&
		queued.specialFlags == DIALOGUE_SPECIAL_EVENT_LOCK_INTERFACE, "what somebody else queued before stays as it was");
	KeepDialogueQueueWords(0);
	CHECK(DialogueQueueLength() == 1 && SummarizeDialogueQueue(&queued) && !queued.specialFlags &&
		queued.quote == QUOTE_ACCEPT_CONTRACT_RENEWAL && queued.character == 21, "and the answer is there to be said");
	EmptyDialogueQueue();

	// Talking to somebody without a name, also in a battle. Stock's screen
	// options for people who can be captured stay out of it.
	gSkillTraitValues.fCOTurncoats = FALSE;
	gGameExternalOptions.fEnemyCanSurrender = gGameExternalOptions.fPlayerCanAsktoSurrender = FALSE;
	using Code = DedicatedCoopTalkCode;
	// An empty field in daylight, where a merc sees farther than the militia hear.
	CHECK(AllocateWorldTileMap(static_cast<UINT32>(WORLD_MAX)), "there is a field");
	if (failures) return 1;
	// Sight asks what the person who is looked at stands on; without this it looks for a ground picture.
	for (INT32 tile = 0; tile < WORLD_MAX; ++tile) GetMapElement(tile).ubTerrainID = FLAT_GROUND;
	gGameExternalOptions.ubStraightSightRange = 13;
	for (auto& modifier : gGameExternalOptions.ubBrightnessVisionMod) modifier = 120;
	TacticalActorVisibility::initializeRanges();
	if (failures) return 1;
	SimulationCommand order = StopMovementCommand{mercId, SimulationCommandSource::NetworkPeer};
	const auto talk = [&]() { return PrepareDedicatedCoopTalk(mercId, personId, order); };
	CHECK(talk() == Code::Prepared && std::get_if<StartConversationCommand>(&order), "a townsman without a name answers");
	merc.perception().setBlindness(2);
	CHECK(talk() == Code::NoSight, "a merc talks to nobody they cannot see");
	merc.perception().setBlindness(0);
	person.collapseState().tactical() = TRUE;
	CHECK(talk() == Code::TargetUnavailable, "nor to somebody who lies collapsed");
	person.collapseState().tactical() = FALSE;
	APBPConstants[AP_TALK] = 6;
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	CHECK(talk() == Code::Prepared, "in a battle too");
	merc.actionPoints().current() = 5;
	CHECK(talk() == Code::TooFewPoints, "for stock's points");
	merc.actionPoints().current() = 50;
	person.position().gridNo() = 80 * WORLD_COLS + 80 + TACTICAL_RANGE;
	CHECK(TACTICAL_RANGE > NPC_TALK_RADIUS && talk() == Code::OutOfRange, "nobody walks up to talk in the middle of a battle");
	person.roster().team() = MILITIA_TEAM; person.identity().bodyType() = REGMALE;
	CHECK(talk() == Code::Prepared, "the militia hear a merc from farther away");
	person.position().gridNo() += 1;
	CHECK(talk() == Code::OutOfRange, "but not from anywhere");
	// An extended ear counts as a radio (CheckIfRadioIsEquipped).
	Item[EXTENDEDEAR].usItemClass = IC_FACE;
	Item[EXTENDEDEAR].hearingrangebonus = 10;
	OBJECTTYPE& ear = merc.inventory()[HEAD1POS];
	ear.initialize(); ear.usItem = EXTENDEDEAR; ear.ubNumberOfObjects = 1; ear.objectStack.resize(1);
	ear.objectStack.front().data.objectStatus = 100;
	merc.perception().setBlindness(2);
	CHECK(talk() == Code::Prepared && std::get_if<StartConversationCommand>(&order), "over a radio the militia hear a merc from anywhere");
	person.roster().team() = CIV_TEAM; person.identity().bodyType() = FATCIV;
	CHECK(talk() == Code::NoSight, "a townsman has to be seen all the same");
	merc.perception().setBlindness(0);
	CHECK(talk() == Code::Prepared && std::get_if<StartConversationCommand>(&order), "and then needs nobody to walk up");
	ear.initialize();
	person.roster().team() = CIV_TEAM; person.position().gridNo() = 80 * WORLD_COLS + 84;
	person.aiBehavior().neutral() = FALSE; person.roster().side() = 1;
	CHECK(talk() == Code::TargetUnavailable, "an enemy is not talked to");
	person.aiBehavior().neutral() = TRUE; person.roster().team() = CREATURE_TEAM;
	CHECK(talk() == Code::TargetUnavailable, "nor is a creature");

	// The Talk button's cursor on one of the team: they say what they think.
	auto& mate = *repository.resolve(1);
	mate.identity().id() = SoldierID{1}; mate.identity().incarnation() = 12; mate.identity().profile() = 22;
	mate.identity().bodyType() = REGMALE; mate.roster().active() = mate.roster().inSector() = TRUE;
	mate.roster().team() = OUR_TEAM; mate.roster().side() = 0; mate.animationPlayback().state() = STANDING;
	mate.deployment().setSector(9, 1, 0); mate.position().gridNo() = 80 * WORLD_COLS + 82;
	mate.vitals().health() = mate.vitals().maximumHealth() = 60;
	mate.employment().mercenaryType() = MERC_TYPE__PLAYER_CHARACTER; // these have one answer only
	mate.renderBindings().faceIndex() = 3;
	SetProfileName(mate.identity().name(), L"Fox");
	CHECK(AdoptJa2TacticalEntity(mate), "a teammate adopted");
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	const TacticalEntityId mateId = GetJa2TacticalEntityId(mate);
	using Outcome = CoopSession::CoopBookOutcome;
	EmptyDialogueQueue();
	one.view.tactical = true;
	const auto silent = [&](Outcome outcome, TacticalEntityId from, TacticalEntityId to) {
		return one.talk(from, to).outcome == outcome && DialogueQueueLength() == 0;
	};
	CHECK(silent(Outcome::Stale, mateId, mercId), "another player's merc says nothing for this one");
	CHECK(silent(Outcome::Stale, mercId, {1, 13}), "somebody else has their place");
	CHECK(silent(Outcome::Refused, mercId, personId), "a townsman is talked to in the other way");
	one.view.tactical = false;
	CHECK(silent(Outcome::NotNow, mercId, mateId), "only in a sector");
	one.view.tactical = true;
	merc.perception().setBlindness(2);
	auto told2 = one.talk(mercId, mateId);
	CHECK(told2.outcome == Outcome::Refused && told2.text.find(L"Fox") != std::wstring::npos && DialogueQueueLength() == 0,
		"stock's words for a teammate out of sight");
	merc.perception().setBlindness(0);
	mate.collapseState().tactical() = TRUE;
	told2 = one.talk(mercId, mateId);
	CHECK(told2.outcome == Outcome::Refused && told2.text.find(L"Fox") != std::wstring::npos && DialogueQueueLength() == 0,
		"and for one who lies collapsed");
	mate.collapseState().tactical() = FALSE;
	CHECK(one.talk(mercId, mateId).outcome == Outcome::Applied && DialogueQueueLines() == 1 && SummarizeDialogueQueue(&queued) &&
		queued.character == 22 && queued.quote == QUOTE_NEGATIVE_COMPANY, "they answer with stock's quote");
	CHECK(DialogueQueueLength() == 2, "and stock asks whether the other merc reacts");
	CHECK(one.talk(mercId, mateId).outcome == Outcome::Applied && one.talk(mercId, mateId).outcome == Outcome::NotNow &&
		DialogueQueueLines() == 2, "a hundred clicks do not talk over everybody else");
	EmptyDialogueQueue();
	mate.identity().profile() = CampaignProfileCode::profile(GameCampaign::Arulco, CampaignProfileCode::Role::Dimitri);
	told2 = one.talk(mercId, mateId);
	CHECK(told2.outcome == Outcome::Applied && told2.text.find(L"Fox") != std::wstring::npos && DialogueQueueLength() == 0,
		"Dmitri has no quote: the player who clicked reads stock's line about him");
	mate.identity().profile() = 22;

	// Whom a client shows the talk cursor on.
	TacticalActorSnapshot own, other;
	own.team = other.team = OUR_TEAM; own.profile = 21; other.profile = 22; other.life = 60;
	own.active = own.inSector = other.active = other.inSector = true; other.animation = STANDING;
	CHECK(CoopClientTeammateTalks(own, other, false), "one of the team");
	other.presentation.bodyType = ROBOTNOWEAPON;
	CHECK(!CoopClientTeammateTalks(own, other, false) && !CoopClientTeammateTalks(other, own, false), "but not the robot");
	other.presentation.bodyType = REGMALE; other.team = CIV_TEAM;
	CHECK(!CoopClientTeammateTalks(own, other, false), "nor anybody else");
	other.team = OUR_TEAM; other.animation = WALKING;
	CHECK(!CoopClientTeammateTalks(own, other, false) && CoopClientTeammateTalks(own, other, true), "nor one who walks by");
	TacticalActorSnapshot seen;
	seen.team = CIV_TEAM; seen.profile = NO_PROFILE; seen.presentation.bodyType = FATCIV; seen.animation = STANDING;
	CHECK(!CoopClientHasName(seen) && CoopClientSaysALine(seen) && !CoopClientWalksBy(seen, false),
		"a townsman without a name who stands still says a line");
	seen.animation = WALKING;
	CHECK(CoopClientWalksBy(seen, false) && !CoopClientWalksBy(seen, true), "one who walks by is not stopped, except in a battle");
	seen.presentation.bodyType = COW;
	CHECK(!CoopClientSaysALine(seen), "a cow says nothing");
	seen.presentation.bodyType = FATCIV; seen.profile = 57;
	CHECK(CoopClientHasName(seen) && !CoopClientSaysALine(seen), "a person with a name has the talk panel");
	seen.profile = 0;
	CHECK(CoopClientHasName(seen), "the first profile is a person too");
	seen.team = ENEMY_TEAM; seen.profile = NO_PROFILE; seen.presentation.bodyType = REGMALE;
	CHECK(CoopClientMayGiveUp(seen) && !CoopClientSaysALine(seen), "an enemy soldier talks about giving up only");
	seen.presentation.bodyType = TANK_NW;
	CHECK(!CoopClientMayGiveUp(seen), "a tank does not");
	seen.presentation.bodyType = REGMALE; seen.profile = 57;
	CHECK(!CoopClientMayGiveUp(seen), "nor an enemy with a name");
	seen.team = CIV_TEAM; seen.profile = NO_PROFILE;
	CHECK(!CoopClientMayGiveUp(seen), "nor a townsman");
	history.stop();
	if (failures) return 1;
	std::puts("native co-op speech tests passed");
	return 0;
}
}

int main(int argc, char** argv)
{
	if (argc == 2 && std::strcmp(argv[1], "--speech") == 0) return TestSpeech();
	if (argc == 2 && std::strcmp(argv[1], "--native-prompts") == 0) return TestNativePrompts();
	if (argc == 2 && std::strcmp(argv[1], "--creatures") == 0) return TestCreatureAttack();
	if (argc == 2 && std::strcmp(argv[1], "--assignments") == 0) return TestAssignments();
	const bool stale = argc == 2 && std::strcmp(argv[1], "--stale") == 0;
	if (argc > 2 || (argc == 2 && !stale)) return 2;
	CHECK(InstallGameSimulationRandom(20260926) == GameSimulationRandomInstallError::None, "native quote RNG installed");
	using Result = DedicatedCoopSurrenderResult;
	using Reply = DedicatedCoopSurrenderReply;
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"native surrender fixture starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	NotifyJa2TacticalWorldLoaded(41);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	gbPlayerNum = OUR_TEAM; is_networked = is_client = is_server = false;
	auto& speaker = *repository.resolve(263);
	speaker.identity().id() = SoldierID{263}; speaker.identity().incarnation() = 72;
	speaker.identity().profile() = NO_PROFILE; speaker.identity().bodyType() = REGMALE;
	speaker.dialogue().clearCivilianQuote();
	speaker.roster().active() = speaker.roster().inSector() = TRUE; speaker.roster().team() = ENEMY_TEAM;
	speaker.vitals().health() = speaker.vitals().maximumHealth() = 100;
	speaker.position().gridNo() = 120; speaker.position().direction() = SOUTH;
	// Native ActionDone still executes, but this stationary fixture has no route
	// or renderer/animation assets to stop. No callback is substituted.
	(void)TacticalActorRouteExecution::setOutOfActionPoints(speaker, true, false);
	speaker.aiPlanning().action() = AI_ACTION_OFFER_SURRENDER;
	speaker.aiPlanning().actionInProgress() = TRUE;
	CHECK(AdoptJa2TacticalEntity(speaker), "exact native enemy speaker adopted");
	DedicatedCoopSurrenderState state, other;
	CHECK(!DeferDedicatedCoopSurrender(speaker) && !DedicatedCoopSurrenderPending(), "unbound host retains normal presentation");
	CHECK(BindDedicatedCoopSurrenderState(state) && BindDedicatedCoopSurrenderState(state) &&
		!BindDedicatedCoopSurrenderState(other), "only one runtime may own the native continuation");
	options.enabled = false; InstallDedicatedServerOptions(options);
	CHECK(!DeferDedicatedCoopSurrender(speaker) && !state.pending(), "single-player retains the native dialog");
	options.enabled = true; options.mode = DedicatedServerMode::Pvp; InstallDedicatedServerOptions(options);
	CHECK(!DeferDedicatedCoopSurrender(speaker) && !state.pending(), "dedicated PvP retains its legacy path");
	options.mode = DedicatedServerMode::Coop; InstallDedicatedServerOptions(options);
	is_networked = true;
	CHECK(!DeferDedicatedCoopSurrender(speaker) && !state.pending(), "legacy networking cannot enter the continuation");
	is_networked = false;
	SimulationRandom expectedQuoteRandom(20260926);
	CHECK(expectedQuoteRandom.restoreCheckpoint(GetGameSimulationRandomSource()->checkpoint()) == SimulationRandomCheckpointError::None,
		"native quote starts from the observed campaign RNG checkpoint");
	(void)expectedQuoteRandom.next(3);
	StartCivQuote(&speaker);
	CHECK(GetGameSimulationRandomSource()->checkpoint() == expectedQuoteRandom.checkpoint(),
		"deferring presentation preserves the real native surrender quote RNG draw");
	CHECK(state.pending() && !state.failure() && DedicatedCoopSurrenderPending() && GamePaused(),
		"native offer reaches an explicit held decision without a quote renderer or local message box");
	if (!state.pending()) return 1;
	CHECK(!HoldDedicatedCoopSurrenderPause() && GamePaused(), "a held pause needs nothing taken back");
	UnPauseGame();
	CHECK(!GamePaused() && HoldDedicatedCoopSurrenderPause() && GamePaused() && !HoldDedicatedCoopSurrenderPause(),
		"a pause given up under the unanswered offer is taken back once");
	const auto offer = *state.pending();
	CHECK(offer.worldGeneration == 41 && offer.speaker == (TacticalEntityId{263, 72}) && offer.turnSerial,
		"offer retains its exact world, turn and native actor incarnation");
	const auto heldRandom = GetGameSimulationRandomSource()->checkpoint();
	StartCivQuote(&speaker);
	CHECK(GetGameSimulationRandomSource()->checkpoint() == heldRandom, "duplicate offer cannot reroll a quote");
	CHECK(state.pending()->id == offer.id && speaker.aiPlanning().action() == AI_ACTION_OFFER_SURRENDER &&
		!(gTacticalStatus.fEnemyFlags & ENEMY_OFFERED_SURRENDER), "duplicate native presentation neither answers nor allocates a new offer");
	CHECK(ReplyToDedicatedCoopSurrender(offer.id + 1, Reply::ContinueFighting) == Result::StaleOffer && state.pending(),
		"wrong offer cannot consume the native action");
	CHECK(ReplyToDedicatedCoopSurrender(offer.id, static_cast<Reply>(99)) == Result::NativeContextChanged && state.pending(),
		"an invalid answer cannot become an implicit refusal");
	if (stale)
	{
		NotifyJa2TacticalWorldLoaded(42);
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
		CHECK(ReplyToDedicatedCoopSurrender(offer.id, Reply::ContinueFighting) == Result::NativeContextChanged && state.pending(),
			"an old-world answer cannot complete a same-slot speaker");
		CHECK(DeferDedicatedCoopSurrender(speaker) && state.failure() && DedicatedCoopSurrenderPending(),
			"overlapping world context latches failure instead of replacing the offer");
		CHECK(ReplyToDedicatedCoopSurrender(offer.id, Reply::ContinueFighting) == Result::Failed,
			"failed continuation cannot retry native effects");
	}
	else
	{
		CHECK(ReplyToDedicatedCoopSurrender(offer.id, Reply::ContinueFighting) == Result::Applied && !state.pending() &&
			!DedicatedCoopSurrenderPending() && (gTacticalStatus.fEnemyFlags & ENEMY_OFFERED_SURRENDER) &&
			speaker.aiPlanning().action() == AI_ACTION_NONE && speaker.aiPlanning().lastAction() == AI_ACTION_OFFER_SURRENDER &&
			!speaker.aiPlanning().actionInProgress(), "explicit refusal executes native ActionDone once for the exact speaker");
		UnPauseGame();
		CHECK(!HoldDedicatedCoopSurrenderPause() && !GamePaused(), "an answered offer holds no pause");
		PauseGame();
		CHECK(ReplyToDedicatedCoopSurrender(offer.id, Reply::Surrender) == Result::NotPending,
			"late conflicting answer cannot reverse the consumed decision");
		state.reset(); gTacticalStatus.fEnemyFlags &= ~ENEMY_OFFERED_SURRENDER;
		speaker.aiPlanning().action() = AI_ACTION_OFFER_SURRENDER;
		StartCivQuote(&speaker);
		CHECK(state.pending() && state.pending()->id > offer.id, "runtime teardown never reuses an offer ID");
	}
	UnbindDedicatedCoopSurrenderState(other);
	CHECK(DedicatedCoopSurrenderPending(), "foreign teardown cannot release the runtime's decision");
	UnbindDedicatedCoopSurrenderState(state);
	CHECK(!DedicatedCoopSurrenderPending(), "owner teardown removes the continuation without choosing a reply");
	if (failures) return 1;
	std::puts("native co-op surrender continuation tests passed");
	return 0;
}
