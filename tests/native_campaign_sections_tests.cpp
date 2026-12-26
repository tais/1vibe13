// The sections of the co-op campaign stream on stock's real data and real files: what the
// server reads is what a client has after loading it, byte for byte, and broken bytes
// change nothing.
#include "types.h"
#include "CoopCampaignSectionData.h"
#include "aim.h"
#include "CampaignClockAdapter.h"
#include "Campaign Types.h"
#include "CampaignStats.h"
#include "email.h"
#include "FileMan.h"
#include "files.h"
#include "finances.h"
#include "Game Clock.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "history.h"
#include "Intelmarket.h"
#include "laptop.h"
#include "LaptopGate.h"
#include "LaptopSave.h"
#include "Merc Hiring.h"
#include "mercs.h"
#include "MilitiaInterface.h"
#include "Overhead.h"
#include "PMC.h"
#include "Quests.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Strategic Status.h"
#include "strategic.h"
#include "Strategic Town Loyalty.h"
#include "TacticalActor.h"
#include "TacticalWorldAdapter.h"
#include "Town Militia.h"
#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "unexpected shutdown: %s\n", message ? message : ""); std::exit(1);
}

// What stock's buttons over the list of mails do in the end (email.cpp).
void SwapMessages(INT32 iIdA, INT32 iIdB);
// Quests.cpp: what the scripts of the campaign remember.
extern INT32 gubModderLuaData[MODDER_LUA_DATA_MAX];

namespace
{
using CoopSession::CoopCampaignSection;
using CoopSession::CoopCampaignSectionCount;
using Bytes = std::vector<std::uint8_t>;
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
struct Files
{
	std::filesystem::path root = std::filesystem::temp_directory_path() /
		("ja2-sections-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	Files()
	{
		std::filesystem::create_directories(root / "TEMP");
		auto* profile = new vfs::CVirtualProfile(L"_SECTIONS_TEST", vfs::Path(root.c_str()), true);
		getVFS()->getProfileStack()->pushProfile(profile);
		auto* tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(root.c_str()));
		CHECK(tree->init(), "private native VFS tree initialized");
		profile->addLocation(tree);
		CHECK(getVFS()->addLocation(tree, profile), "private native VFS tree mounted");
	}
	~Files()
	{
		vfs::CVirtualFileSystem::shutdownVFS();
		std::error_code ignored; std::filesystem::remove_all(root, ignored);
	}
};

void WriteLedger(const char* name, const Bytes& bytes)
{
	const HWFILE file = FileOpen(const_cast<STR>(name), FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS, FALSE);
	UINT32 written = 0;
	CHECK(file && FileWrite(file, bytes.data(), static_cast<UINT32>(bytes.size()), &written) && written == bytes.size(),
		"a ledger is written");
	if (file) FileClose(file);
}

void MemoryFiles()
{
	const HWFILE out = FileCreateMemory();
	UINT32 done = 0;
	CHECK(out && FileWrite(out, "campaign", 8, &done) && done == 8 && FileGetPos(out) == 8 && FileGetSize(out) == 8, "memory is written");
	CHECK(FileSeek(out, 2, FILE_SEEK_FROM_START) && FileWrite(out, "MP", 2, &done) && FileGetSize(out) == 8 &&
		FileSeek(out, 12, FILE_SEEK_FROM_START) && FileWrite(out, "!", 1, &done), "memory is written in the middle and past its end");
	Bytes bytes;
	CHECK(FileTakeMemory(out, bytes) && bytes.size() == 13 && std::string(bytes.begin(), bytes.begin() + 8) == "caMPaign" &&
		!bytes[8] && bytes[12] == '!', "what was written is taken");
	CHECK(!FileTakeMemory(out, bytes) && !FileWrite(out, "x", 1, &done), "it is closed then");
	const HWFILE in = FileOpenMemory(bytes.data(), static_cast<UINT32>(bytes.size()));
	std::array<char, 8> text{};
	CHECK(in && FileRead(in, text.data(), 4, &done) && text[0] == 'c' && FileGetPos(in) == 4 && !FileCheckEndOfFile(in), "memory is read");
	CHECK(FileSeek(in, 1, FILE_SEEK_FROM_END) && FileRead(in, text.data(), 1, &done) && text[0] == '!' && FileCheckEndOfFile(in), "from its end too");
	text.fill('x');
	CHECK(!FileRead(in, text.data(), 3, &done) && !done && !text[0] && !text[2], "past the end there are zeros");
	CHECK(!FileWrite(in, "x", 1, &done) && !FileTakeMemory(in, bytes), "a file to read is not written");
	FileClose(in);
	const HWFILE empty = FileOpenMemory(nullptr, 0);
	CHECK(empty && FileCheckEndOfFile(empty), "no bytes are a file too");
	FileClose(empty);
}

// Something in every section, all of it different from what a new process has.
void Campaign()
{
	gGameOptions.fGunNut = TRUE; gGameOptions.ubDifficultyLevel = 2; gGameOptions.fNewTraitSystem = TRUE;
	gubQuest[3] = 1; gubFact[117] = 1; gubFact[NUM_FACTS - 1] = 1;
	gStrategicStatus.ubHighestProgress = 37; gStrategicStatus.usPlayerKills = 321; gStrategicStatus.usVIPsTotal = 2;
	gsMercArriveSectorX = 9; gsMercArriveSectorY = 1;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 2)].fEnemyControlled = TRUE;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(16, 16)].fEnemyControlled = TRUE;
	MAX_NUMBER_MERCS = 2; AimMercArray[0] = 7; AimMercArray[1] = 12;
	NUMBER_OF_MERCS = 1; LAST_MERC_ID = 0; NUMBER_OF_BAD_MERCS = 3; gubMercArray[0] = 40;
	gConditionsForMercAvailability[0].ProfilId = 40; gConditionsForMercAvailability[0].usMoneyPaid = 5000;
	LaptopSaveInfo.iCurrentBalance = 34567; LaptopSaveInfo.gubPlayersMercAccountStatus = 1;
	LaptopSaveInfo.gubLastMercIndex = 6; LaptopSaveInfo.iIMPIndex = 51;
	InitBookMarkList();
	SetBookMark(AIM_BOOKMARK); SetBookMark(MERC_BOOKMARK);
	for (unsigned i = 0; i < NUM_PROFILES; ++i)
	{
		MERCPROFILESTRUCT& profile = gMercProfiles[i];
		(void)(std::swprintf)(profile.zNickname, 10, L"Merc%u", i);
		profile.bLifeMax = static_cast<INT8>(i % 90); profile.bLife = profile.bLifeMax;
		profile.sSalary = static_cast<INT16>(i * 11); profile.bMercStatus = i % 3 ? 0 : MERC_ANNOYED_BUT_CAN_STILL_CONTACT;
		profile.Type = i < 40 ? PROFILETYPE_AIM : PROFILETYPE_NPC;
		profile.sSectorX = 5; profile.sSectorY = 6; profile.bSectorZ = 1; profile.sGridNo = 7777;
	}
	std::wstring subject = L"Bestellung \u2014 Gr\u00FC\u00DFe";
	AddEmailMessage(10, 2, subject.data(), 700, 5, FALSE, 1, 2, 3, 4, 5, 6, 51, 7, 0, 3);
	std::wstring second = L"Intro";
	AddEmailMessage(12, 3, second.data(), 800, 1, TRUE, 0, 0, 0, 0, 0, 0, -1, -1, 0, 0);
	WriteLedger(FINANCES_DATA_FILE, Bytes{1, 2, 3, 4, 5, 6, 7, 8, 9});
	WriteLedger(HISTORY_DATA_FILE, Bytes{9, 8, 7});
	WriteLedger(FILES_DAT_FILE, Bytes{4, 4});
	NUM_FACILITY_TYPES = 2;
	gFacilityTypes[1].usFacilityFlags = FACILITYTYPE_PMCENTRYPOINT;
	gFacilityLocations[SECTOR(14, 9)][1].fFacilityHere = TRUE;
	gPMCData.usTotalMoneyEarned = 7200; gPMCData.usRegularsHired = 6; gPMCData.usRegularsAvailable = 9; gPMCData.usVeteransAvailable = 3;
	PMCReinforcesHireEvent team{};
	team.usSectorToArrive = SECTOR(14, 9); team.usRegulars = 6; team.usVeterans = 1; team.usTimeToArrive = 3000;
	gPMCHiringEvents.assign(1, team);
	// A general nobody found: the first line of the intel market.
	gStrategicStatus.usVIPsLeft = 2;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(4, 4)].usFlags = ENEMY_VIP_PRESENT;
	LaptopSaveInfo.sIntelInfoForThisHour[0] = 0; LaptopSaveInfo.sIntelInfoForThisHour[1] = -2;
	gubModderLuaData[203] = 1; gubModderLuaData[MODDER_LUA_DATA_MAX - 1] = -9;
	gTownLoyalty[2].ubRating = 63; gTownLoyalty[MAX_TOWNS - 1].ubRating = 7;
	gGameExternalOptions.fIndividualMilitia = TRUE;
	gIndividualMilitiaVector.clear();
	for (UINT32 id = 1; id <= 2; ++id)
	{
		MILITIA militia;
		militia.id = id; militia.flagmask = id == 2 ? MILITIAFLAG_DEAD : 0;
		militia.origin = MO_ARULCO; militia.originsector = SECTOR(9, 1); militia.sector = SECTOR(9, 1); militia.age = 30;
		militia.militiarank = REGULAR_MILITIA; militia.bodytype = REGMALE; militia.skin = militia.hair = 1;
		militia.forename = 3; militia.surname = 4; militia.callsign = 0;
		militia.healthratio = 87.5f; militia.kills = 5; militia.assists = 2; militia.promotionpoints = 12.0f;
		MILITIA_BATTLEREPORT report;
		report.id = 1500; report.flagmask = MILITIA_BATTLEREPORT_FLAG_PROMOTED;
		militia.history.assign(id + 3, report);
		gIndividualMilitiaVector.push_back(militia);
	}
	gCampaignStats.clear();
	Incident_Stats battle;
	battle.usID = 1; battle.usTime = 1500; battle.usSector = SECTOR(9, 1); battle.usIncidentFlags = INCIDENT_WIN;
	battle.usKills[CAMPAIGNHISTORY_SD_ENEMY_ARMY] = 11; battle.usShots[CAMPAIGNHISTORY_SD_MERC] = 97;
	gCampaignStats.AddNewIncident(battle);
	for (const UINT16 slot : {UINT16{0}, UINT16{3}})
	{
		TacticalActor& actor = GetJa2SoldierRepository().record(slot);
		actor.initialize();
		actor.identity().id() = SoldierID{slot};
		actor.identity().profile() = static_cast<UINT8>(7 + slot);
		(void)(std::swprintf)(actor.identity().name(), 10, L"Actor%u", static_cast<unsigned>(slot));
		actor.roster().active() = TRUE; actor.roster().team() = OUR_TEAM;
		actor.vitals().health() = static_cast<INT8>(50 + slot); actor.vitals().maximumHealth() = 80;
		actor.deployment().setSector(9, 1, 0);
		actor.employment().endTime() = 9000 + slot;
	}
}

// A process that knows nothing of this campaign.
void Forget()
{
	gGameOptions = {};
	std::fill(std::begin(gubQuest), std::end(gubQuest), UINT8{0});
	std::fill(std::begin(gubFact), std::end(gubFact), UINT8{0});
	gStrategicStatus = {};
	gsMercArriveSectorX = gsMercArriveSectorY = 0;
	for (INT16 y = 1; y <= 16; ++y)
		for (INT16 x = 1; x <= 16; ++x) StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].fEnemyControlled = x == 1;
	MAX_NUMBER_MERCS = NUMBER_OF_MERCS = LAST_MERC_ID = NUMBER_OF_BAD_MERCS = 0;
	std::fill(AimMercArray, AimMercArray + NUM_PROFILES, UINT8{0});
	std::fill(gubMercArray, gubMercArray + NUM_PROFILES, UINT8{0});
	std::fill(gConditionsForMercAvailability, gConditionsForMercAvailability + NUM_PROFILES, CONTITION_FOR_MERC_AVAILABLE{});
	LaptopSaveInfo.iCurrentBalance = 1; LaptopSaveInfo.gubPlayersMercAccountStatus = 0;
	LaptopSaveInfo.gubLastMercIndex = 0; LaptopSaveInfo.iIMPIndex = 0;
	for (unsigned i = 0; i < NUM_PROFILES; ++i) gMercProfiles[i].initialize();
	ShutDownEmailList();
	FileDelete(const_cast<STR>(FINANCES_DATA_FILE));
	WriteLedger(HISTORY_DATA_FILE, Bytes(100, 1));
	gFacilityLocations[SECTOR(14, 9)][1].fFacilityHere = FALSE;
	NUM_FACILITY_TYPES = 0;
	gPMCData = {};
	gPMCHiringEvents.clear();
	StrategicMap[CALCULATE_STRATEGIC_INDEX(4, 4)].usFlags = 0;
	std::fill(std::begin(gubModderLuaData), std::end(gubModderLuaData), 0);
	for (TOWN_LOYALTY& town : gTownLoyalty) town.ubRating = 0;
	gIndividualMilitiaVector.clear();
	gCampaignStats.clear();
	Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();
	for (std::size_t slot = 0; slot < soldiers.capacity(); ++slot) soldiers.record(slot).initialize();
}

void OutAndIn()
{
	Campaign();
	std::array<Bytes, CoopCampaignSectionCount> server;
	for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
	{
		const auto section = static_cast<CoopCampaignSection>(i);
		CHECK(CaptureCoopCampaignSection(section, server[i]) && !server[i].empty(), "a section is read");
		CHECK(server[i].size() <= CoopSession::MaximumCoopCampaignSectionBytes(section), "a section fits its pages");
		Bytes again;
		CHECK(CaptureCoopCampaignSection(section, again) && again == server[i], "reading it changes nothing");
		std::printf("section %u: %u bytes\n", static_cast<unsigned>(i), static_cast<unsigned>(server[i].size()));
	}
	const auto placed = [](const MERCPROFILESTRUCT& profile, int x, int y, int z, int grid) {
		return profile.sSectorX == x && profile.sSectorY == y && profile.bSectorZ == z && profile.sGridNo == grid;
	};
	CHECK(placed(gMercProfiles[60], 5, 6, 1, 7777), "reading the campaign moves nobody");
	Forget();
	gLaptopGate.mirror = true;
	Bytes present;
	for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
	{
		const auto section = static_cast<CoopCampaignSection>(i);
		CHECK(!CaptureCoopCampaignSection(section, present) || present != server[i] || section == CoopCampaignSection::Shipments ||
			section == CoopCampaignSection::Files, "a new process has something else");
		CHECK(LoadCoopCampaignSection(section, server[i]), "a section is loaded");
	}
	for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
	{
		const bool same = CaptureCoopCampaignSection(static_cast<CoopCampaignSection>(i), present) && present == server[i];
		if (!same) std::printf("section %u differs\n", static_cast<unsigned>(i));
		CHECK(same, "the copy is the server's, byte for byte");
	}
	CHECK(gMercProfiles[12].Type == PROFILETYPE_AIM && !std::wcscmp(gMercProfiles[12].zNickname, L"Merc12") &&
		gMercProfiles[9].bMercStatus == MERC_ANNOYED_BUT_CAN_STILL_CONTACT && placed(gMercProfiles[12], 5, 6, 1, 7777),
		"a profile is whole");
	CHECK(placed(gMercProfiles[60], 0, 0, 0, 0), "but nobody is told where a stranger is");
	CHECK(pEmailList && pEmailList->Next && !pEmailList->Next->Next &&
		!std::wcscmp(pEmailList->pSubject, L"Bestellung \u2014 Gr\u00FC\u00DFe") && pEmailList->EmailType == 3 &&
		!pEmailList->fRead && pEmailList->Next->fRead && gEmailT[pEmailList->iId].EmailType == 3, "the mail is whole");
	const TacticalActor& actor = GetJa2SoldierRepository().record(3);
	CHECK(actor.roster().active() && actor.identity().profile() == 10 && actor.vitals().health() == 53 &&
		actor.employment().endTime() == 9003 && !GetJa2SoldierRepository().record(1).roster().active(), "the team is whole");
	CHECK(LaptopSaveInfo.iCurrentBalance == 34567 && gubFact[117] == 1, "the laptop's records are whole");
	CHECK(PMCLandingSectors() == std::vector<UINT8>{static_cast<UINT8>(SECTOR(14, 9))} && gPMCData.usRegularsAvailable == 9 &&
		gPMCHiringEvents.size() == 1 && gPMCHiringEvents[0].usRegulars == 6, "the company's records are whole");
	LaptopIntelOffer offers[LaptopIntelOffers];
	ReadIntelOffers(offers);
	CHECK(offers[0].number == 0 && offers[0].text == 8 && offers[0].price == 50 && offers[1].number == -2 &&
		gubModderLuaData[203] == 1 && gubModderLuaData[MODDER_LUA_DATA_MAX - 1] == -9, "and the intel market's");
	CHECK(gCampaignStats.usNumIncidents == 1 && gCampaignStats.mIncidentVector.size() == 1 &&
		gCampaignStats.mIncidentVector[0].usKills[CAMPAIGNHISTORY_SD_ENEMY_ARMY] == 11 && gCampaignStats.usShots[CAMPAIGNHISTORY_SD_MERC] == 97,
		"and the history of the battles");
	CHECK(gGameExternalOptions.usReportsToLoad == 0, "of which this machine's own saves would keep none");
	CHECK(gTownLoyalty[2].ubRating == 63, "the factories' page knows what the towns think");
	MILITIA militia;
	CHECK(TotalNumberIndividualMilitia() == 2 && GetMilitia(1, &militia) && militia.kills == 5 && militia.healthratio == 87.5f &&
		militia.history.size() == 4 && militia.history[3].id == 1500 && GetMilitia(2, &militia) && (militia.flagmask & MILITIAFLAG_DEAD) &&
		gLaptopGate.roster == 1, "the militia are whole, one by one");
	CHECK(MilitiaMayLeaveSector(SECTOR(9, 1)) && !MilitiaMayLeaveSector(SECTOR(13, 2)), "and the page knows where they may go home");
	unsigned held = 0;
	for (INT16 y = 1; y <= 16; ++y)
		for (INT16 x = 1; x <= 16; ++x) held += StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].fEnemyControlled ? 1 : 0;
	CHECK(held == 2 && StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 2)].fEnemyControlled &&
		StrategicMap[CALCULATE_STRATEGIC_INDEX(16, 16)].fEnemyControlled, "Bobby Ray's form knows where the army is");

	// Half a section, or one with something behind it, is not taken and nothing changes.
	for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
	{
		const auto section = static_cast<CoopCampaignSection>(i);
		// The ledgers are files of any length; the hash of the stream guards them.
		if (section == CoopCampaignSection::Finances || section == CoopCampaignSection::History ||
			section == CoopCampaignSection::Files) continue;
		Bytes half(server[i].begin(), server[i].begin() + static_cast<std::ptrdiff_t>(server[i].size() / 2)), more = server[i];
		more.push_back(0);
		CHECK(!LoadCoopCampaignSection(section, half) && !LoadCoopCampaignSection(section, more), "a broken section is refused");
		// A team that does not load is no team; a merc's record says itself where it ends.
		if (section == CoopCampaignSection::Mercs) continue;
		CHECK(CaptureCoopCampaignSection(section, present) && present == server[i], "and changes nothing");
	}
	// Mail sorted another way is the same mail.
	std::swap(pEmailList->iId, pEmailList->Next->iId);
	std::swap(pEmailList->pSubject, pEmailList->Next->pSubject);
	CHECK(CaptureCoopCampaignSection(CoopCampaignSection::Mail, present) && present != server[6], "another mail is another mail");
	CHECK(LoadCoopCampaignSection(CoopCampaignSection::Mail, server[6]) &&
		CaptureCoopCampaignSection(CoopCampaignSection::Mail, present) && present == server[6], "the server's mail comes back");
	// The player sorted the list; then a mail comes. It is the last one, as in stock.
	const auto shown = [] {
		std::vector<INT32> ids;
		const Email* before = nullptr;
		for (const Email* mail = pEmailList; mail; before = mail, mail = mail->Next)
		{
			CHECK(mail->Prev == before, "the list holds together both ways");
			ids.push_back(mail->iId);
		}
		return ids;
	};
	gLaptopGate.mirror = false;
	std::wstring third = L"Third";
	AddEmailMessage(20, 1, third.data(), 900, 1, FALSE, 0, 0, 0, 0, 0, 0, -1, -1, 0, 0);
	gLaptopGate.mirror = true;
	Bytes three;
	CHECK(CaptureCoopCampaignSection(CoopCampaignSection::Mail, three) && LoadCoopCampaignSection(CoopCampaignSection::Mail, server[6]) &&
		(shown() == std::vector<INT32>{0, 1}), "two mails in the order they came");
	SwapMessages(0, 1);
	CHECK((shown() == std::vector<INT32>{1, 0}) && LoadCoopCampaignSection(CoopCampaignSection::Mail, three) &&
		(shown() == std::vector<INT32>{1, 0, 2}), "the order of the player stays");
	CHECK(LoadCoopCampaignSection(CoopCampaignSection::Mail, server[6]) && (shown() == std::vector<INT32>{1, 0}), "also when a mail goes");
	ShutDownEmailList();
	UnloadCoopCampaignMercs();
	CHECK(!GetJa2SoldierRepository().record(0).roster().active(), "the team is taken out again");

	// A battle starts while the laptop is open: by the time the laptop's mercs go, the
	// battle's own table is bound. They leave the table they came into, and only that one.
	Ja2SoldierRepository& stock = GetJa2SoldierRepository();
	CHECK(LoadCoopCampaignSection(CoopCampaignSection::Mercs, server[10]) && stock.record(3).roster().active(), "the team is in again");
	constexpr std::size_t BattleSlots = 20;
	const auto records = std::make_unique<TacticalActor[]>(BattleSlots);
	std::array<TacticalActor*, BattleSlots> slots{};
	Ja2SoldierRepository battle(records.get(), slots.data(), BattleSlots);
	battle.initializeSlots();
	battle.record(5).roster().active() = TRUE;
	BindJa2SoldierRepository(battle);
	UnloadCoopCampaignMercs();
	CHECK(battle.record(5).roster().active(), "who stands in the battle stays");
	BindJa2SoldierRepository(stock);
	CHECK(!stock.record(0).roster().active() && !stock.record(3).roster().active(), "the laptop's mercs are gone");
	stock.record(1).roster().active() = TRUE;
	UnloadCoopCampaignMercs();
	CHECK(stock.record(1).roster().active(), "nothing is taken out twice");
	stock.record(1).initialize();
}
}

int main()
{
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "native fixture starts");
	if (failures) return 1;
	Files files;
	GetJa2SoldierRepository().initializeSlots(); ResetJa2TacticalActorRosters();
	gbPlayerNum = OUR_TEAM;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{17};
	InitializeJa2CampaignClock(86400 + 8 * 3600);
	MemoryFiles();
	OutAndIn();
	if (!failures) std::puts("native campaign sections: all right");
	return failures ? 1 : 0;
}
