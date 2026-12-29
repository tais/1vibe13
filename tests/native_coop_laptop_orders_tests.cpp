// Stock's laptop between a co-op client and the server, on stock's own functions, actors
// and private ledger files: what an order does on the server, what it refuses, and that a
// page of a client changes nothing of its copy but asks the server.
#include "types.h"
#include "Animation Data.h"
#include "Assignments.h"
#include "BobbyRGuns.h"
#include "BobbyRMailOrder.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "Campaign Types.h"
#include "CampaignStats.h"
#include "CharProfile.h"
#include "CoopCampaignSectionData.h"
#include "CoopImpOrder.h"
#include "CoopLaptopSeen.h"
#include "DedicatedCoopCampaignStart.h"
#include "DedicatedCoopIntelMap.h"
#include "DedicatedCoopLaptopOrders.h"
#include "DedicatedCoopMercOwners.h"
#include "DedicatedCoopMissionBootstrap.h"
#include "Dialogue Control.h"
#include "DropDown.h"
#include "email.h"
#include "FileMan.h"
#include "files.h"
#include "finances.h"
#include "florist Gallery.h"
#include "florist Order Form.h"
#include "Game Clock.h"
#include "Game Event Hook.h"
#include "Game Events.h"
#include "Game Init.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "himage.h"
#include "history.h"
#include "imgfmt.h"
#include "IMP Confirm.h"
#include "IMP Portraits.h"
#include "insurance Contract.h"
#include "Intelmarket.h"
#include "Interface.h"
#include "Item Types.h"
#include "laptop.h"
#include "LaptopGate.h"
#include "LaptopSave.h"
#include "Meanwhile.h"
#include "MemMan.h"
#include "Merc Hiring.h"
#include "Map Screen Interface Map.h"
#include "mercs.h"
#include "mercs Account.h"
#include "MilitiaInterface.h"
#include "MessageBoxScreen.h"
#include "Overhead.h"
#include "PMC.h"
#include "PostalService.h"
#include "Queen Command.h"
#include "Quests.h"
#include "SaveLoadGame.h"
#include "Soldier Palette.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Strategic Status.h"
#include "strategic.h"
#include "strategicmap.h"
#include "TacticalActor.h"
#include "TacticalActorLifecycle.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Town Militia.h"
#include "vobject.h"
#include "World Tile Map.h"
#include "worlddef.h"

#include <Multiplayer/CoopCampaignStart.h>
#include <Multiplayer/CoopIntelMap.h>
#include <Multiplayer/CoopLaptopOrders.h>

#include "coop_laptop_watch.h"

#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <numeric>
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

// The pages' own functions, called as their buttons and boxes call them.
void MercAuthorizePaymentMessageBoxCallBack(UINT8 bExitValue);
BOOLEAN MercFilesHireMerc(UINT8 ubMercID);
void SelectLinkRegionCallBack_WHO_Contract(MOUSE_REGION* pRegion, INT32 iReason);
void FilterProductionData();
void callbacktoggle(INT32 usId);
void WriteAlteredProductionData();
void MilitiaPersonalDataTableFireConfirmationCallback(UINT8 val);
void BtnFlowerOrderSendButtonCallback(GUI_BUTTON* btn, INT32 reason);
void PMCButtonCallback(GUI_BUTTON* btn, INT32 reason);
void PMCTeamHireCallback(GUI_BUTTON* btn, INT32 reason);
void BuyLinkRegionCallBack(MOUSE_REGION* pRegion, INT32 iReason);
void IntelBuyButtonCallback(GUI_BUTTON* btn, INT32 reason);
void IntelSellButtonCallback(GUI_BUTTON* btn, INT32 reason);
extern std::vector<PDestinationStruct> gDestinationTable;
extern std::size_t gCurrentlySelectedFlowerLocation;
extern INT32 gPMCButton[4], gIntelBuyButton[2], gIntelSellButton[5];
extern LaptopIntelOffer sIntelInfo[LaptopIntelOffers];
extern std::vector<std::pair<INT16, STR16>> gPhotoFactsTakenVector;
extern INT16 gPhotoFactsCurrentTaken;
extern UINT32 guiMercCompareBulletImage;
// Quests.cpp: what the scripts of the campaign remember.
extern INT32 gubModderLuaData[MODDER_LUA_DATA_MAX];
extern CPostalService gPostalService;
extern UINT32 uiMeanWhileFlags;
extern INT32 giMercTotalContractCharge;

namespace
{
using namespace CoopSession;
using Bytes = std::vector<std::uint8_t>;
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); std::fflush(stdout); } } while (0)

constexpr std::uint8_t AimMerc = 0, MercMerc = 40, ImpSlot = 51;
constexpr std::int32_t Money = 50000;

void WriteImage(const std::filesystem::path& path, std::uint16_t frames)
{
	std::filesystem::create_directories(path.parent_path());
	STCIHeader header{};
	std::memcpy(header.cID, "STCI", 4);
	header.uiOriginalSize = frames; header.uiStoredSize = frames * 3;
	header.fFlags = STCI_INDEXED | STCI_ETRLE_COMPRESSED;
	header.usWidth = header.usHeight = 1; header.Indexed.uiNumberOfColours = 256;
	header.Indexed.usNumberOfSubImages = frames;
	header.Indexed.ubRedDepth = header.Indexed.ubGreenDepth = header.Indexed.ubBlueDepth = 8;
	header.ubDepth = 8; header.uiAppDataSize = frames * sizeof(AuxObjectData);
	std::ofstream file(path, std::ios::binary);
	file.write(reinterpret_cast<const char*>(&header), sizeof(header));
	std::array<STCIPaletteElement, 256> palette{}; palette[1] = {64, 96, 128};
	file.write(reinterpret_cast<const char*>(palette.data()), sizeof(palette));
	for (unsigned i = 0; i < frames; ++i)
	{
		STCISubImage image{}; image.uiDataOffset = i * 3; image.uiDataLength = 3;
		image.usHeight = image.usWidth = 1;
		file.write(reinterpret_cast<const char*>(&image), sizeof(image));
	}
	const char pixel[3] = {1, 1, 0};
	for (unsigned i = 0; i < frames; ++i) file.write(pixel, sizeof(pixel));
	AuxObjectData aux{}; aux.ubNumberOfFrames = 1;
	for (unsigned i = 0; i < frames; ++i) file.write(reinterpret_cast<const char*>(&aux), sizeof(aux));
	CHECK(file.good(), "a picture is written");
}

// Four colours, one for hair, skin, trousers and shirt each.
void WriteColours(const std::filesystem::path& path)
{
	std::filesystem::create_directories(path.parent_path());
	std::ofstream file(path, std::ios::binary);
	const auto number = [&](UINT32 value) { file.write(reinterpret_cast<const char*>(&value), sizeof(value)); };
	const auto byte = [&](unsigned value) { file.put(static_cast<char>(value)); };
	number(4);
	for (unsigned range = 0; range < 4; ++range) byte(1);
	for (unsigned range = 0; range < 4; ++range) { byte(range); byte(range); }
	number(4);
	unsigned range = 0;
	for (const char* const name : {"BROWNHEAD", "PINKSKIN", "BLUEPANTS", "WHITEVEST"})
	{
		PaletteRepID id{};
		std::copy(name, name + std::strlen(name), id);
		byte(range++);
		file.write(id, sizeof(id));
		byte(1);
		for (unsigned part = 0; part < 3; ++part) byte(100);
	}
	CHECK(file.good(), "the colours are written");
}

struct Fixture
{
	std::filesystem::path root = std::filesystem::temp_directory_path() /
		("ja2-coop-laptop-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	Fixture()
	{
		WriteImage(root / "FACES/01.sti", 1); WriteImage(root / "FACES/02.sti", 1); WriteImage(root / "IMPFACES/03.sti", 1);
		WriteImage(root / "ANIMS/S_MERC/S_WALK.STI", 8);
		WriteColours(root / "BINARYDATA/ja2pal.dat");
		std::filesystem::create_directories(root / "TEMP");
		ledgers();
		{
			// The photos of the campaign's own script, without their words.
			std::filesystem::create_directories(root / "scripts");
			std::ofstream script(root / "scripts" / "Overhead.lua");
			script << "function GetPhotoData(state)\n"
				"for i = 200, 209 do if GetModderLUAFact(i) == state then SetPhotoFactLaptopData(state, i, 'Someone') end end\n"
				"end\n"
				"function SetPhotoState(photo, state) SetModderLUAFact(photo, state) end\n";
			CHECK(script.good(), "a script is written");
			std::ofstream map(root / "scripts" / "strategicmap.lua");
			map << "function GetIntelAndQuestMapData(level)\n"
				"if GetModderLUAFact(320) == 1 then error('a broken script') end\n"
				"if level == 0 then\n"
				"SetIntelAndQuestMapDataForSector(13, 3, -1, 8, 'Find somebody', '')\n"
				"SetIntelAndQuestMapDataForSector(13, 3, -1, 9, 'Gr\\195\\188\\195\\159e', 'W')\n"
				"end end\n"
				// A factory with two lines, and a third that some quest still closes.
				"function GetFactoryLeftoverProgress(x, y, z, facility, line)\n"
				"if x == 13 and y == 2 and facility == 1 and line < 2 then return GetModderLUAFact(300 + line) - 1 end\n"
				"return -20 end\n"
				"function SetFactoryLeftoverProgress(x, y, z, facility, line, left) SetModderLUAFact(300 + line, 1 + left) end\n";
			CHECK(map.good(), "and the map's");
			// The third bouquet costs 45. Stock's texts are written one letter up.
			std::filesystem::create_directories(root / "BINARYDATA");
			std::vector<std::uint16_t> gallery(10 * (FLOR_GALLERY_TEXT_TOTAL_SIZE) / 2, 0);
			const std::size_t price = (2 * (FLOR_GALLERY_TEXT_TOTAL_SIZE) + FLOR_GALLERY_TEXT_TITLE_SIZE) / 2;
			gallery[price] = L'4' + 1; gallery[price + 1] = L'5' + 1;
			std::ofstream texts(root / "BINARYDATA" / "FlowerDesc.edt", std::ios::binary);
			texts.write(reinterpret_cast<const char*>(gallery.data()), static_cast<std::streamsize>(gallery.size() * 2));
			CHECK(texts.good(), "the florist's prices are written");
		}
		// The postal service: Meduna is the eighth place of stock's list. By the next day costs more.
		std::wstring name = L"Somewhere";
		(void)gPostalService.AddDeliveryMethod(name.data());
		(void)gPostalService.AddDeliveryMethod(name.data());
		for (UINT32 place = 0; place < 8; ++place)
		{
			(void)gPostalService.AddDestination(place, static_cast<UINT8>(place + 1), 1, 0, 0, name.data());
			(void)gPostalService.SetDestinationDeliveryInfo(0, place, 30, 1);
			(void)gPostalService.SetDestinationDeliveryInfo(1, place, 10, 3);
		}
		CHECK(InitializeMemoryManager(), "memory starts");
		auto* profile = new vfs::CVirtualProfile(L"_COOP_LAPTOP", vfs::Path(root.c_str()), true);
		getVFS()->getProfileStack()->pushProfile(profile);
		auto* tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(root.c_str()));
		CHECK(tree->init(), "the private files are there");
		profile->addLocation(tree);
		CHECK(getVFS()->addLocation(tree, profile), "and mounted");
		CHECK(InitializeFileManager(nullptr) && InitializeVideoObjectManager(), "the readers start");
		CHECK(LoadPaletteData() && guiNumReplacements == 4, "the colours are known");
		CHECK(AllocateWorldTileMap(WORLD_MAX), "a world without a map");
		LoadGameAPBPConstants();
	}
	~Fixture()
	{
		clear();
		DeletePaletteData(); guiNumReplacements = 0;
		ReleaseWorldTileMap(); ShutdownVideoObjectManager(); ShutdownFileManager();
		vfs::CVirtualFileSystem::shutdownVFS(); ShutdownMemoryManager();
		std::error_code ignored; std::filesystem::remove_all(root, ignored);
	}
	void ledgers() const
	{
		std::ofstream finance(root / "TEMP/finances.dat", std::ios::binary | std::ios::trunc);
		finance.write(reinterpret_cast<const char*>(&Money), sizeof(Money));
		std::ofstream history(root / "TEMP/History.dat", std::ios::binary | std::ios::trunc);
	}
	void clear()
	{
		auto& repository = GetJa2SoldierRepository();
		for (std::size_t slot = 0; slot < repository.capacity(); ++slot)
		{
			auto* actor = repository.resolve(slot);
			if (actor && actor->roster().active()) CHECK(TacticalActorLifecycle::destroy(*actor), "a merc is taken out");
		}
		GetJa2CampaignEventQueue().clear();
		ShutDownEmailList();
	}
	// A campaign with one merc on offer at each site, an I.M.P. place, two mails and money.
	void campaign()
	{
		clear();
		gLaptopGate = {};
		ledgers();
		LaptopSaveInfo.iCurrentBalance = Money;
		gCampaignStats.clear();
		InitializeJa2CampaignClock(86400 + 8 * 3600);
		std::fill(std::begin(gubFact), std::end(gubFact), UINT8{0});
		for (unsigned i = 0; i < NUM_PROFILES; ++i)
		{
			gMercProfiles[i].initialize();
			gMercProfiles[i].Type = PROFILETYPE_NPC;
		}
		person(AimMerc, PROFILETYPE_AIM, 1, L"Barry");
		person(MercMerc, PROFILETYPE_MERC, 2, L"Biff");
		gMercProfiles[ImpSlot].Type = PROFILETYPE_IMP;
		gIMPValues[3] = {};
		gIMPValues[3].uiIndex = 3; gIMPValues[3].PortraitId = 3; gIMPValues[3].Enabled = 1; gIMPValues[3].bSex = MALE;
		gGameExternalOptions.iIMPProfileCost = 3000; gGameExternalOptions.fDynamicIMPProfileCost = FALSE;
		for (unsigned i = 0; i < NUM_PROFILES; ++i)
		{
			gConditionsForMercAvailability[i] = {};
			gConditionsForMercAvailability[i].uiAlternateIndex = 255;
			gubMercArray[i] = NO_PROFILE;
		}
		gubMercArray[0] = MercMerc; gConditionsForMercAvailability[0].ProfilId = MercMerc;
		gConditionsForMercAvailability[0].StartMercsAvailable = TRUE;
		NUMBER_OF_MERCS = 1; LAST_MERC_ID = 0; gubCurMercIndex = 0;
		LaptopSaveInfo.gubLastMercIndex = 0;
		LaptopSaveInfo.gubPlayersMercAccountStatus = MERC_NO_ACCOUNT;
		LaptopSaveInfo.uiSpeckQuoteFlags = 0; LaptopSaveInfo.uiFlowerOrderNumber = 1000;
		LaptopSaveInfo.fNewMercsAvailableAtMercSite = TRUE; LaptopSaveInfo.ubPlayerBeenToMercSiteStatus = 0;
		LaptopSaveInfo.fIMPCompletedFlag = FALSE;
		std::fill(std::begin(LaptopSaveInfo.iBookMarkList), std::end(LaptopSaveInfo.iBookMarkList), -1);
		for (auto& value : LaptopSaveInfo.ubDeadCharactersList) value = -1;
		for (auto& value : LaptopSaveInfo.ubLeftCharactersList) value = -1;
		for (auto& value : LaptopSaveInfo.ubOtherCharactersList) value = -1;
		std::wstring first = L"First", second = L"Second";
		AddEmailMessage(10, 2, first.data(), 700, 5, FALSE, 1, 2, 3, 4, 5, 6, -1, -1, 0, 0);
		AddEmailMessage(12, 3, second.data(), 800, 1, FALSE, 0, 0, 0, 0, 0, 0, -1, -1, 0, 0);
	}
	// She was not told of any flowers yet.
	static void quietQueen()
	{
		uiMeanWhileFlags = 0;
		gModSettings.AllMeanwhileCutscene = TRUE;
	}
	static void person(std::uint8_t id, UINT32 type, UINT8 face, const wchar_t* name)
	{
		MERCPROFILESTRUCT& profile = gMercProfiles[id];
		profile.Type = type; profile.bMercStatus = 0; profile.uiDayBecomesAvailable = 0;
		(void)(std::swprintf)(profile.zName, 30, L"%ls", name);
		(void)(std::swprintf)(profile.zNickname, 10, L"%ls", name);
		profile.ubBodyType = REGMALE; profile.bLife = profile.bLifeMax = 80; profile.ubFaceIndex = face;
		profile.bAgility = profile.bDexterity = profile.bStrength = profile.bWisdom = 80; profile.bExpLevel = 5;
		profile.uiBlinkFrequency = 3000; profile.uiExpressionFrequency = 2000;
		profile.sSalary = 100; profile.uiWeeklySalary = 600; profile.uiBiWeeklySalary = 1100;
		std::fill(profile.inv.begin(), profile.inv.end(), NOTHING);
		std::fill(std::begin(profile.bHated), std::end(profile.bHated), -1);
		std::fill(std::begin(profile.bBuddy), std::end(profile.bBuddy), -1);
		profile.bLearnToHate = profile.bLearnToLike = -1; profile.bDeathRate = profile.bReputationTolerance = 100;
	}
};

TacticalActor* Hired(std::uint8_t profile) { return FindSoldierByProfileID(profile, TRUE); }

unsigned Landings(std::uint8_t profile)
{
	const TacticalActor* const merc = Hired(profile);
	unsigned count = 0;
	for (const STRATEGICEVENT* event = GetStrategicEventListHead(); event; event = event->next)
		if (merc && event->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC && event->uiParam == merc->identity().id().i) ++count;
	return count;
}

PeerIdentity Player(std::uint8_t number)
{
	PeerIdentity player{};
	player[0] = number;
	return player;
}
// Who sits at the laptop.
PeerIdentity Someone = Player(1);

// The map, a loaded sector that is won, or one that is not.
enum class Where { Map, Won, Battle, Loading };

CoopBookAnswer Run(CoopLaptopOrder kind, Bytes bytes, Where where = Where::Map)
{
	CoopBookView view;
	view.player = Someone;
	view.strategic = where == Where::Map; view.tactical = where == Where::Won || where == Where::Battle;
	view.securedSector = where == Where::Won ? 1 : 0;
	CoopBookOrder order;
	order.sessionEpoch = order.number = 1;
	order.kind = CoopLaptopOrderKind(kind);
	order.bytes = std::move(bytes);
	for (const CoopBookOrderRow& row : DedicatedCoopLaptopOrders())
		if (row.kind == order.kind) return row.run(view, order);
	CHECK(false, "the server knows every order of the laptop");
	return {};
}
template <class Order>
CoopBookAnswer Send(CoopLaptopOrder kind, const Order& order, Where where = Where::Map)
{
	return Run(kind, WriteCoopLaptopOrder(order).bytes(), where);
}
bool Says(const CoopBookAnswer& answer, CoopLaptopRefusal why)
{
	return answer.outcome == CoopBookOutcome::Refused && answer.detail == static_cast<std::uint32_t>(why);
}

void Nonsense(Fixture& fixture)
{
	fixture.campaign();
	for (unsigned kind = 0; kind <= static_cast<unsigned>(CoopLaptopOrder::HandInPhoto); ++kind)
		CHECK(Run(static_cast<CoopLaptopOrder>(kind), Bytes(700, 0xFF)).outcome == CoopBookOutcome::Invalid, "noise is no order");
	for (const CoopLaptopOrder kind : {CoopLaptopOrder::SubscribeWho, CoopLaptopOrder::SwitchFactories, CoopLaptopOrder::DismissMilitia})
		CHECK(Run(kind, Bytes(700, 0xFF)).outcome == CoopBookOutcome::Invalid, "nor in the second chapter");
	CHECK(LaptopSaveInfo.iCurrentBalance == Money && !Hired(AimMerc) && !Hired(MercMerc) &&
		GetJa2CampaignEventQueue().empty(), "and changes nothing");
}

void Mail(Fixture& fixture)
{
	fixture.campaign();
	const EmailPtr first = GetEmailMessage(0);
	CHECK(first && !first->fRead, "a new mail");
	if (!first) return;
	CoopMailOrder order;
	order.id = first->iId; order.date = 1;
	CHECK(Send(CoopLaptopOrder::Mail, order).outcome == CoopBookOutcome::Applied && !GetEmailMessage(0)->fRead,
		"another mail with its number is left alone");
	order.date = static_cast<std::uint32_t>(first->iDate);
	CHECK(Send(CoopLaptopOrder::Mail, order, Where::Battle).outcome == CoopBookOutcome::Applied && GetEmailMessage(0)->fRead,
		"a mail is read, in a sector too");
	order.remove = true;
	CHECK(Send(CoopLaptopOrder::Mail, order).outcome == CoopBookOutcome::Applied && pEmailList && !pEmailList->Next,
		"a mail is thrown away");
	CHECK(Send(CoopLaptopOrder::Mail, order).outcome == CoopBookOutcome::Applied && pEmailList && !pEmailList->Next,
		"twice is once");
}

void Files(Fixture& fixture)
{
	fixture.campaign();
	if (FileExists(const_cast<STR>(FILES_DAT_FILE))) (void)FileDelete(const_cast<STR>(FILES_DAT_FILE));
	(void)AddFilesToPlayersLog(SLAY_BACKGROUND, 3, 0, nullptr, nullptr);
	(void)AddFilesToPlayersLog(REXALL_BACKGROUND, 9, 0, nullptr, nullptr);
	CoopFileOrder order;
	order.code = SLAY_BACKGROUND; order.date = 4;
	const auto unread = [] { LookForUnreadFiles(); return fNewFilesInFileViewer != FALSE; };
	CHECK(Send(CoopLaptopOrder::ReadFile, order).outcome == CoopBookOutcome::Applied && unread(), "two files are new");
	order.date = 3;
	CHECK(Send(CoopLaptopOrder::ReadFile, order).outcome == CoopBookOutcome::Applied && unread(), "one is read, one is new");
	order.code = REXALL_BACKGROUND; order.date = 9;
	CHECK(Send(CoopLaptopOrder::ReadFile, order, Where::Battle).outcome == CoopBookOutcome::Applied && !unread(),
		"both are read, in a sector too");
}

void Aim(Fixture& fixture)
{
	fixture.campaign();
	CoopAimHireOrder order;
	order.profile = AimMerc; order.days = 7; order.price = 600;
	const CoopBookAnswer fight = Send(CoopLaptopOrder::HireAim, order, Where::Battle);
	CHECK(fight.outcome == CoopBookOutcome::NotNow && !fight.text.empty() && !Hired(AimMerc),
		"nobody is hired during a battle, and the player hears why");
	CHECK(Send(CoopLaptopOrder::HireAim, order, Where::Loading).outcome == CoopBookOutcome::NotNow && !Hired(AimMerc),
		"nor while a sector loads");
	order.price = 599;
	CHECK(Send(CoopLaptopOrder::HireAim, order).outcome == CoopBookOutcome::Stale && !Hired(AimMerc),
		"the player never pays more than they saw");
	order.price = 600; LaptopSaveInfo.iCurrentBalance = Money;
	order.profile = MercMerc;
	CHECK(Send(CoopLaptopOrder::HireAim, order).outcome == CoopBookOutcome::Invalid, "A.I.M. does not have everyone");
	order.profile = AimMerc; order.days = 3;
	CHECK(Send(CoopLaptopOrder::HireAim, order).outcome == CoopBookOutcome::Invalid, "nor every contract");
	order.days = 7;
	const CoopBookAnswer answer = Send(CoopLaptopOrder::HireAim, order);
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail > GetWorldTotalMin(), "an A.I.M. merc is hired");
	CHECK(Hired(AimMerc) && Landings(AimMerc) == 1 && LaptopSaveInfo.iCurrentBalance == Money - 600, "for the price they saw");
	CHECK(Send(CoopLaptopOrder::HireAim, order).outcome == CoopBookOutcome::Stale && LaptopSaveInfo.iCurrentBalance == Money - 600,
		"nobody is hired twice");

	// Equipment: sold once, or a new kit every time where the settings say so.
	fixture.campaign();
	MERCPROFILESTRUCT& profile = gMercProfiles[AimMerc];
	constexpr UINT16 Torch = 6;
	const UINT32 items = gMAXITEMS_READ;
	gMAXITEMS_READ = 10;
	Item[Torch].usItemClass = IC_MISC; Item[Torch].ubPerPocket = 1;
	profile.inv[HANDPOS] = Torch; profile.bInvStatus[HANDPOS] = 100; profile.bInvNumber[HANDPOS] = 1;
	gMercProfileGear[AimMerc][1].AbsolutePrice = 250;
	profile.ubMiscFlags |= PROFILE_MISC_FLAG_ALREADY_USED_ITEMS;
	order.gear = true; order.kit = 1; order.price = 850;
	CHECK(Send(CoopLaptopOrder::HireAim, order).outcome == CoopBookOutcome::Stale && !Hired(AimMerc) &&
		LaptopSaveInfo.iCurrentBalance == Money, "nobody comes without the equipment the player asked for");
	gGameExternalOptions.fGearKitsAlwaysAvailable = TRUE;
	CHECK(Send(CoopLaptopOrder::HireAim, order).outcome == CoopBookOutcome::Applied && Hired(AimMerc) &&
		LaptopSaveInfo.iCurrentBalance == Money - 850 && !profile.usOptionalGearCost &&
		(profile.ubMiscFlags & PROFILE_MISC_FLAG_ALREADY_USED_ITEMS) && Hired(AimMerc)->inventory()[HANDPOS].usItem == Torch,
		"who had equipment before can be given another kit");
	gGameExternalOptions.fGearKitsAlwaysAvailable = FALSE;
	gMercProfileGear[AimMerc][1].AbsolutePrice = 0;
	// Something that cannot be made: refused, with words.
	fixture.campaign();
	profile.inv[HANDPOS] = Torch; profile.bInvStatus[HANDPOS] = 101; profile.bInvNumber[HANDPOS] = 1;
	profile.usOptionalGearCost = 250;
	order.kit = -1;
	const CoopBookAnswer undeliverable = Send(CoopLaptopOrder::HireAim, order);
	CHECK(Says(undeliverable, CoopLaptopRefusal::Other) && !undeliverable.text.empty() && !Hired(AimMerc) &&
		LaptopSaveInfo.iCurrentBalance == Money, "and the player hears why");
	profile.inv[HANDPOS] = NOTHING; profile.bInvStatus[HANDPOS] = profile.bInvNumber[HANDPOS] = 0;
	gMAXITEMS_READ = items;

	fixture.campaign();
	CoopAimTalkOrder talk;
	talk.profile = AimMerc;
	CHECK(Send(CoopLaptopOrder::AimTalk, talk).outcome == CoopBookOutcome::Applied &&
		(gMercProfiles[AimMerc].ubMiscFlags3 & PROFILE_MISC_FLAG3_PLAYER_LEFT_MSG_FOR_MERC_AT_AIM), "the machine takes a message");
	talk.annoyed = true;
	CHECK(Send(CoopLaptopOrder::AimTalk, talk).outcome == CoopBookOutcome::Applied &&
		gMercProfiles[AimMerc].bMercStatus == MERC_ANNOYED_BUT_CAN_STILL_CONTACT, "who waits too long is annoyed");
	CHECK(Send(CoopLaptopOrder::AimTalk, talk).outcome == CoopBookOutcome::Applied &&
		gMercProfiles[AimMerc].bMercStatus == MERC_ANNOYED_WONT_CONTACT && GetJa2CampaignEventQueue().size() == 2,
		"then more so, for some hours each time");
}

void Merc(Fixture& fixture)
{
	fixture.campaign();
	CoopMercHireOrder order;
	order.profile = MercMerc;
	CHECK(Send(CoopLaptopOrder::HireMerc, order).outcome == CoopBookOutcome::Refused, "M.E.R.C. wants an account first");
	CHECK(Run(CoopLaptopOrder::OpenMercAccount, {}, Where::Battle).outcome == CoopBookOutcome::Applied &&
		LaptopSaveInfo.gubPlayersMercAccountStatus == MERC_ACCOUNT_VALID, "an account is opened");
	gConditionsForMercAvailability[0].StartMercsAvailable = FALSE;
	CHECK(Send(CoopLaptopOrder::HireMerc, order).outcome == CoopBookOutcome::Stale && !Hired(MercMerc),
		"who is not on the site cannot be hired");
	gConditionsForMercAvailability[0].StartMercsAvailable = TRUE;
	gsMercArriveSectorX = 0;
	CHECK(Send(CoopLaptopOrder::HireMerc, order).outcome == CoopBookOutcome::NotNow && !Hired(MercMerc) &&
		GetJa2CampaignEventQueue().empty(), "nobody is hired who has nowhere to land");
	gsMercArriveSectorX = 9;
	gMercProfiles[MercMerc].ubMiscFlags |= PROFILE_MISC_FLAG_ALREADY_USED_ITEMS;
	order.gear = true;
	CHECK(Send(CoopLaptopOrder::HireMerc, order).outcome == CoopBookOutcome::Stale && !Hired(MercMerc),
		"nor with equipment that was sold before");
	gMercProfiles[MercMerc].ubMiscFlags &= ~PROFILE_MISC_FLAG_ALREADY_USED_ITEMS;
	order.gear = false;
	const CoopBookAnswer answer = Send(CoopLaptopOrder::HireMerc, order);
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail > GetWorldTotalMin() && Hired(MercMerc) &&
		Landings(MercMerc) == 1 && LaptopSaveInfo.iCurrentBalance == Money, "a M.E.R.C. merc is hired on credit");
	CHECK(Send(CoopLaptopOrder::HireMerc, order).outcome == CoopBookOutcome::Stale, "once");

	gMercProfiles[MercMerc].iMercMercContractLength = 4;
	LaptopSaveInfo.iCurrentBalance = 399;
	CHECK(Says(Run(CoopLaptopOrder::PayMercs, {}), CoopLaptopRefusal::NoMoney) &&
		gMercProfiles[MercMerc].iMercMercContractLength == 4, "M.E.R.C. is not paid with nothing");
	LaptopSaveInfo.iCurrentBalance = Money;
	fixture.ledgers();
	const CoopBookAnswer paid = Run(CoopLaptopOrder::PayMercs, {});
	CHECK(paid.outcome == CoopBookOutcome::Applied && paid.detail == 1 && LaptopSaveInfo.iCurrentBalance == Money - 400 &&
		!gMercProfiles[MercMerc].iMercMercContractLength, "the account is settled");
	CHECK(Run(CoopLaptopOrder::PayMercs, {}).outcome == CoopBookOutcome::Applied && LaptopSaveInfo.iCurrentBalance == Money - 400,
		"nobody pays twice");
}

std::size_t Mails()
{
	std::size_t count = 0;
	for (EmailPtr mail = pEmailList; mail; mail = mail->Next) ++count;
	return count;
}

CoopImpOrder NewImp()
{
	CoopImpOrder order;
	order.price = 3000;
	ImpCharacter& character = order.character;
	character.fullName = L"Test Person"; character.nickname = L"Tester";
	character.stats.fill(60); character.level = 1; character.portrait = 3; character.bodyType = REGMALE;
	character.hair = "BROWNHEAD"; character.skin = "PINKSKIN"; character.pants = "BLUEPANTS"; character.vest = "WHITEVEST";
	character.choseGear = true;
	return order;
}

void Imp(Fixture& fixture)
{
	fixture.campaign();
	CoopImpOrder order = NewImp();
	order.character.stats[0] = 101;
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Invalid, "nobody is better than 100");
	order = NewImp(); order.character.portrait = 7;
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Invalid, "a face that is not there is none");
	order = NewImp(); order.character.disability = NUM_DISABILITIES;
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Invalid, "nor a weakness nobody knows");
	order = NewImp(); order.character.background = NUM_BACKGROUND;
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Invalid, "nor such a past");
	order = NewImp(); order.character.character = NUM_CHAR_TRAITS;
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Invalid, "nor such a character");
	for (std::string ImpCharacter::* const colour : {&ImpCharacter::hair, &ImpCharacter::skin, &ImpCharacter::pants, &ImpCharacter::vest})
		for (const char* const name : {"REDBEARD", ""})
		{
			order = NewImp(); order.character.*colour = name;
			CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Invalid,
				"a colour nobody knows would stop the server in the next sector");
		}
	for (std::wstring ImpCharacter::* const name : {&ImpCharacter::fullName, &ImpCharacter::nickname})
	{
		order = NewImp(); (order.character.*name).clear();
		CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Invalid, "a character has a name");
	}
	CHECK(gMercProfiles[ImpSlot].Type == PROFILETYPE_IMP, "whoever is refused does not take the place away");
	order = NewImp(); gsMercArriveSectorX = 0;
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::NotNow, "there has to be a place to land");
	gsMercArriveSectorX = 9;
	order = NewImp(); order.price = 2999;
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Stale, "a character has its price");
	order = NewImp(); LaptopSaveInfo.iCurrentBalance = 100;
	CHECK(Says(Send(CoopLaptopOrder::HireImp, order), CoopLaptopRefusal::NoMoney), "that has to be paid");
	LaptopSaveInfo.iCurrentBalance = Money;
	CHECK(!gMercProfiles[ImpSlot].zName[0] && !Hired(ImpSlot) && !LaptopSaveInfo.fIMPCompletedFlag, "a refusal leaves the place free");

	const CoopBookAnswer answer = Send(CoopLaptopOrder::HireImp, order);
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == ImpSlot, "the character gets its place");
	const MERCPROFILESTRUCT& profile = gMercProfiles[ImpSlot];
	CHECK(!std::wcscmp(profile.zName, L"Test Person") && !std::wcscmp(profile.zNickname, L"Tester") && profile.bLifeMax == 60 &&
		profile.bMarksmanship == 60 && profile.ubFaceIndex == 3 && !std::strcmp(profile.VEST, "WHITEVEST"), "as the player made it");
	CHECK(Hired(ImpSlot) && GetJa2TacticalEntityId(*Hired(ImpSlot)).valid(), "and can be shown to the players");
	CHECK(Hired(ImpSlot) && Landings(ImpSlot) == 1 && Hired(ImpSlot)->employment().totalLength() == -1 &&
		LaptopSaveInfo.iCurrentBalance == Money - 3000 && LaptopSaveInfo.fIMPCompletedFlag, "and joins for good");
	CHECK(Mails() == 3, "I.M.P. writes about the results");
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Refused && LaptopSaveInfo.iCurrentBalance == Money - 3000,
		"there was one place");

	// From a saved file: stock writes no mail then. A trait of the other trait system is none.
	fixture.campaign();
	gGameOptions.fNewTraitSystem = FALSE;
	order = NewImp(); order.character.saved = true;
	order.character.traits[0] = LOCKPICKING_OT; order.character.traits[1] = SURVIVAL_NT;
	CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Applied && Hired(ImpSlot) && Mails() == 2 &&
		profile.bSkillTraits[0] == LOCKPICKING_OT && profile.bSkillTraits[1] == NO_SKILLTRAIT_OT, "a saved character comes back");

	// The equipment the campaign deals out: stock gives a lockpicker's tools only to who knows
	// machines, and asks the page about that, which nobody opened on the server.
	constexpr UINT16 Tools = 5;
	const UINT32 items = gMAXITEMS_READ;
	gMAXITEMS_READ = 10;
	Item[Tools].usItemClass = IC_MISC; Item[Tools].ubCoolness = 1; Item[Tools].ubPerPocket = 1;
	IMP_ITEM_CHOICE_TYPE& choice = gIMPItemChoices[IMP_LOCKPICKING];
	choice.ubChoices = choice.ubNumItems = 1; choice.bItemNo[0] = Tools;
	for (const UINT8 mechanical : {UINT8{0}, UINT8{60}})
	{
		fixture.campaign();
		order = NewImp(); order.character.choseGear = false;
		order.character.traits[0] = LOCKPICKING_OT; order.character.stats[8] = mechanical;
		CHECK(Send(CoopLaptopOrder::HireImp, order).outcome == CoopBookOutcome::Applied, "a character without chosen equipment");
		CHECK((std::find(profile.inv.begin(), profile.inv.end(), Tools) != profile.inv.end()) == (mechanical != 0),
			"gets what stock would give them");
	}
	choice = {};
	gMAXITEMS_READ = items;
}

// The new game's laptop. Whoever is hired there, on any of the three sites, comes with the
// helicopter that opens the campaign and belongs to the player who hired them.
void FirstTeam(Fixture& fixture)
{
	fixture.campaign();
	const PeerIdentity ann = Player(1), bob = Player(2);
	const auto owners = std::make_unique<CoopActorOwnershipLedger>();
	BindDedicatedCoopMercOwners(owners.get());
	gTacticalStatus.fDidGameJustStart = TRUE;
	gGameExternalOptions.iGameStartingTime = GetWorldTotalMin() * 60;
	gGameExternalOptions.iFirstArrivalDelay = 6 * 3600;
	gGameExternalOptions.ubDefaultArrivalSectorX = 9; gGameExternalOptions.ubDefaultArrivalSectorY = 1;
	SectorInfo[SECTOR(9, 1)].ubNumAdmins = 4;
	LaptopSaveInfo.gubPlayersMercAccountStatus = MERC_ACCOUNT_VALID;
	CHECK(InspectDedicatedCoopStarterCampaign() == DedicatedCoopStarterCampaignState::UntouchedInitial, "nobody is hired yet");

	const auto says = [](const PeerIdentity& player) {
		CoopBookView view;
		view.player = player; view.strategic = true;
		CoopBookWriter ready;
		ready.flag(true);
		CoopBookOrder order;
		order.kind = CoopCampaignStartReadyOrder; order.bytes = ready.bytes();
		return RunDedicatedCoopReadyToLand(view, order).outcome == CoopBookOutcome::Applied;
	};
	const auto theirs = [&](std::uint8_t profile, const PeerIdentity& player) {
		const TacticalActor* const merc = Hired(profile);
		const PeerIdentity* const owner = merc ? owners->ownerOf(GetJa2TacticalEntityId(*merc)) : nullptr;
		return owner && *owner == player && merc->deployment().strategicInsertionCode() == INSERTION_CODE_CHOPPER;
	};
	std::size_t team = 0;
	const auto hires = [&](const PeerIdentity& player, std::uint8_t profile, const std::function<CoopBookAnswer()>& hire) {
		ObserveDedicatedCoopCampaignStart({ann, bob}, (std::max)(team, std::size_t{1}), 1000 + team);
		CHECK(says(ann) && says(bob) && DedicatedCoopFirstTeamLands(), "both want to land");
		Someone = player;
		CHECK(hire().outcome == CoopBookOutcome::Applied && theirs(profile, player), "who hires a merc owns them");
		CHECK(!DedicatedCoopFirstTeamLands(), "and who still hires is not ready to land");
		++team;
		CHECK(InspectDedicatedCoopStarterCampaign() == DedicatedCoopStarterCampaignState::PreparedInitial,
			"the first team can wait for another evening");
	};
	hires(ann, AimMerc, [] {
		CoopAimHireOrder order;
		order.profile = AimMerc; order.days = 7; order.price = 600;
		return Send(CoopLaptopOrder::HireAim, order);
	});
	hires(bob, MercMerc, [] {
		CoopMercHireOrder order;
		order.profile = MercMerc;
		return Send(CoopLaptopOrder::HireMerc, order);
	});
	const auto letters = [] {
		unsigned count = 0;
		for (const STRATEGICEVENT* event = GetStrategicEventListHead(); event; event = event->next)
			if (event->ubCallbackID == EVENT_HAVENT_MADE_IMP_CHARACTER_EMAIL && event->uiTimeStamp >= 2 * 86400 + 8 * 3600 &&
				event->uiTimeStamp < 2 * 86400 + 12 * 3600) ++count;
		return count;
	};
	LeaveDedicatedCoopFirstLaptop();
	CHECK(letters() == 1, "I.M.P. writes the next morning to who has no character of their own");
	hires(bob, ImpSlot, [] { return Send(CoopLaptopOrder::HireImp, NewImp()); });
	LeaveDedicatedCoopFirstLaptop();
	CHECK(letters() == 1, "and to nobody else");
	CHECK(theirs(AimMerc, ann) && theirs(MercMerc, bob), "everybody keeps their own");

	EndDedicatedCoopCampaignStart();
	BindDedicatedCoopMercOwners(nullptr);
	Someone = Player(1);
	SectorInfo[SECTOR(9, 1)].ubNumAdmins = 0;
	gTacticalStatus.fDidGameJustStart = FALSE;
}

// The laptop over a sector the players have won, while the others go on in it.
void BesideAWonSector(Fixture& fixture)
{
	fixture.campaign();
	SetJa2TacticalWorldSector(4, 4, 0);
	NotifyJa2TacticalWorldLoaded(1);
	const PeerIdentity ann = Player(1);
	const auto owners = std::make_unique<CoopActorOwnershipLedger>();
	BindDedicatedCoopMercOwners(owners.get());
	const auto onTheWay = [&](std::uint8_t profile) {
		const TacticalActor* const merc = Hired(profile);
		const PeerIdentity* const owner = merc ? owners->ownerOf(GetJa2TacticalEntityId(*merc)) : nullptr;
		return owner && *owner == ann && Landings(profile) == 1 && merc->assignment().current() == IN_TRANSIT &&
			!merc->roster().inSector();
	};
	CoopAimHireOrder aim;
	aim.profile = AimMerc; aim.days = 7; aim.price = 600;
	CHECK(Send(CoopLaptopOrder::HireAim, aim, Where::Won).outcome == CoopBookOutcome::Applied && onTheWay(AimMerc),
		"A.I.M. sends who is hired beside a loaded sector");
	LaptopSaveInfo.gubPlayersMercAccountStatus = MERC_ACCOUNT_VALID;
	CoopMercHireOrder merc;
	merc.profile = MercMerc;
	CHECK(Send(CoopLaptopOrder::HireMerc, merc, Where::Won).outcome == CoopBookOutcome::Applied && onTheWay(MercMerc),
		"and so does M.E.R.C.");
	CHECK(Send(CoopLaptopOrder::HireImp, NewImp(), Where::Won).outcome == CoopBookOutcome::Applied && onTheWay(ImpSlot),
		"and I.M.P.");
	CoopFlowerOrder flowers;
	flowers.price = 100; flowers.destination = 1;
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers, Where::Won).outcome == CoopBookOutcome::Applied, "flowers are sold there too");
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers, Where::Battle).outcome == CoopBookOutcome::NotNow, "but not in a battle");
	CHECK(IsJa2TacticalWorldLoaded() && gWorldSectorX == 4 && gWorldSectorY == 4, "and the sector stays as it is");
	BindDedicatedCoopMercOwners(nullptr);
	NotifyJa2TacticalWorldUnloaded();
	ClearJa2TacticalWorldSector();
}

void ShopAndFlowers(Fixture& fixture)
{
	fixture.campaign();
	CoopFlowerOrder flowers;
	// Black roses and a fruit cake with the third bouquet, by the next day: 45 + 20 + 10 + 30 / 2.
	flowers.bouquet = 2; flowers.extras = 2 | 8; flowers.nextDay = true; flowers.destination = 1; flowers.price = 89;
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Stale &&
		LaptopSaveInfo.iCurrentBalance == Money, "the florist knows the price");
	flowers.price = 100;
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Applied &&
		LaptopSaveInfo.iCurrentBalance == Money - 90 && LaptopSaveInfo.uiFlowerOrderNumber > 1000, "flowers are paid");
	LaptopSaveInfo.iCurrentBalance = 89;
	CHECK(Says(Send(CoopLaptopOrder::SendFlowers, flowers), CoopLaptopRefusal::NoMoney), "if there is money");
	LaptopSaveInfo.iCurrentBalance = Money;
	flowers.destination = 8;
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Invalid, "they need somewhere to go");
	flowers.destination = 1; flowers.bouquet = 10;
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Invalid, "and there are ten bouquets");
	flowers.bouquet = 2; flowers.extras = 16;
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Invalid &&
		LaptopSaveInfo.iCurrentBalance == Money, "with four extras");

	CoopBobbyRayOrder cart;
	cart.items.push_back({1, 0, 1, false});
	LaptopSaveInfo.fBobbyRSiteCanBeAccessed = FALSE;
	CHECK(Send(CoopLaptopOrder::BuyFromBobbyRay, cart).outcome == CoopBookOutcome::Invalid, "a closed shop sells nothing");
	LaptopSaveInfo.fBobbyRSiteCanBeAccessed = TRUE; cart.destination = 60000;
	gGameExternalOptions.ubBobbyRayMaxPurchaseAmount = 10;
	CHECK(Send(CoopLaptopOrder::BuyFromBobbyRay, cart).outcome == CoopBookOutcome::Invalid &&
		LaptopSaveInfo.iCurrentBalance == Money, "nor one that delivers nowhere");

	CoopInsuranceOrder insurance;
	insurance.profile = AimMerc; insurance.days = 7; insurance.price = 1000;
	CHECK(Send(CoopLaptopOrder::Insure, insurance).outcome == CoopBookOutcome::Stale, "who is not hired is not insured");
}

unsigned Events(UINT8 callback, UINT32 value)
{
	unsigned count = 0;
	for (const STRATEGICEVENT* event = GetStrategicEventListHead(); event; event = event->next)
		if (event->ubCallbackID == callback && event->uiParam == value) ++count;
	return count;
}

// Queen Deidranna answers the first flowers she gets, some days later.
void FlowersForTheQueen(Fixture& fixture)
{
	constexpr std::uint16_t Meduna = 7;
	for (const bool nextDay : {true, false})
	{
		fixture.campaign();
		fixture.quietQueen();
		CoopFlowerOrder flowers;
		flowers.price = 100; flowers.destination = Meduna; flowers.nextDay = nextDay;
		CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Applied, "flowers go to Meduna");
		const STRATEGICEVENT* event = GetStrategicEventListHead();
		while (event && event->ubCallbackID != EVENT_MEANWHILE) event = event->next;
		CHECK(event && event->uiParam == FLOWERS && event->uiTimeStamp >= GetWorldTotalSeconds() + (nextDay ? 20 : 24) * 3600 &&
			event->uiTimeStamp <= GetWorldTotalSeconds() + (nextDay ? 24 : 72) * 3600, "and the queen gets them as soon as the player paid for");
		CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Applied &&
			Events(EVENT_MEANWHILE, FLOWERS) == 1, "she is told once");
	}
	fixture.quietQueen();
}

// The private military company sends militia for money.
void Company(Fixture& fixture)
{
	constexpr UINT8 Airport = SECTOR(13, 2), Elsewhere = SECTOR(12, 2);
	const auto start = [&] {
		fixture.campaign();
		gGameExternalOptions.fPMC = TRUE; gGameExternalOptions.fIndividualMilitia = FALSE;
		gGameExternalOptions.iMilitiaTrainingCost = 750; gGameExternalOptions.iTrainingSquadSize = 10;
		gGameExternalOptions.iRegularCostModifier = 1; gGameExternalOptions.iVeteranCostModifier = 2;
		gPMCData = {};
		gPMCData.usRegularsAvailable = 10; gPMCData.usVeteransAvailable = 4;
		gPMCHiringEvents.clear();
		NUM_FACILITY_TYPES = 2;
		gFacilityTypes[1].usFacilityFlags = FACILITYTYPE_PMCENTRYPOINT;
		gFacilityLocations[Airport][1].fFacilityHere = TRUE;
		StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(Airport)].fEnemyControlled = FALSE;
	};
	start();
	CHECK(PMCLandingSectors() == std::vector<UINT8>{Airport}, "there is one airport");
	CoopPmcOrder order;
	order.regulars = 6; order.veterans = 2; order.sector = Airport;
	order.price = PMCTeamCost(order.regulars, order.veterans);
	CHECK(order.price > 0 && order.price <= Money, "a team costs something");
	CHECK(Send(CoopLaptopOrder::HirePmcTeam, order, Where::Battle).outcome == CoopBookOutcome::NotNow, "not in a battle");
	const auto untouched = [] {
		return LaptopSaveInfo.iCurrentBalance == Money && gPMCHiringEvents.empty() && gPMCData.usRegularsAvailable == 10 &&
			gPMCData.usVeteransAvailable == 4 && GetJa2CampaignEventQueue().empty();
	};
	order.sector = Elsewhere;
	CHECK(Send(CoopLaptopOrder::HirePmcTeam, order).outcome == CoopBookOutcome::Stale && untouched(), "nobody lands without an airport");
	order.sector = Airport; order.veterans = 5;
	CHECK(Send(CoopLaptopOrder::HirePmcTeam, order).outcome == CoopBookOutcome::Stale && untouched(), "who is not there cannot come");
	order.veterans = 2; --order.price;
	CHECK(Send(CoopLaptopOrder::HirePmcTeam, order).outcome == CoopBookOutcome::Stale && untouched(), "nor for more than the player saw");
	++order.price;
	LaptopSaveInfo.iCurrentBalance = order.price - 1;
	CHECK(Says(Send(CoopLaptopOrder::HirePmcTeam, order), CoopLaptopRefusal::NoMoney), "a team has to be paid");
	LaptopSaveInfo.iCurrentBalance = Money;
	CHECK(untouched(), "a refusal costs nothing");
	CoopPmcOrder nobody = order;
	nobody.regulars = nobody.veterans = 0;
	CHECK(Send(CoopLaptopOrder::HirePmcTeam, nobody).outcome == CoopBookOutcome::Invalid, "nobody is no team");

	const std::int32_t price = order.price;
	order.price += 100;
	CHECK(Send(CoopLaptopOrder::HirePmcTeam, order, Where::Won).outcome == CoopBookOutcome::Applied &&
		LaptopSaveInfo.iCurrentBalance == Money - price, "a team is hired for what it costs, also beside a sector that is won");
	CHECK(gPMCData.usRegularsAvailable == 4 && gPMCData.usVeteransAvailable == 2 && gPMCHiringEvents.size() == 1 &&
		gPMCHiringEvents[0].usRegulars == 6 && gPMCHiringEvents[0].usVeterans == 2 &&
		gPMCHiringEvents[0].usSectorToArrive == Airport && Events(EVENT_PMC_REINFORCEMENT_ARRIVAL, gPMCHiringEvents[0].usId) == 1,
		"and is on its way");
	CHECK(Send(CoopLaptopOrder::HirePmcTeam, order).outcome == CoopBookOutcome::Stale &&
		LaptopSaveInfo.iCurrentBalance == Money - price && gPMCHiringEvents.size() == 1, "the other player has to look again");

	StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(Airport)].fEnemyControlled = TRUE;
	order.regulars = 1; order.veterans = 0; order.price = PMCTeamCost(1, 0);
	CHECK(PMCLandingSectors().empty() && Send(CoopLaptopOrder::HirePmcTeam, order).outcome == CoopBookOutcome::Stale,
		"a lost airport takes nobody");
	start();
	gGameExternalOptions.fPMC = FALSE;
	CHECK(Send(CoopLaptopOrder::HirePmcTeam, order).outcome == CoopBookOutcome::Invalid && untouched(), "the settings can close the company");
	gFacilityLocations[Airport][1].fFacilityHere = FALSE;
	NUM_FACILITY_TYPES = 0;
	gPMCData = {};
	gPMCHiringEvents.clear();
}

// What a writer of the map's pages sends; nothing: no page.
std::vector<std::uint8_t> MapPage(void (*write)(const CoopBookView&, CoopBookPublisher&), bool strategic = true, bool tactical = false)
{
	CoopBookView view;
	view.strategic = strategic;
	view.tactical = tactical;
	CoopBookPublisher book;
	TransportPeer transport{};
	write(view, book);
	CoopBookPage page;
	book.flush(transport, 5, [&](const std::uint8_t* bytes, std::size_t size) { return DecodeCoopBookPage(bytes, size, page); });
	CHECK(page.bytes.empty() || page.chapter == CoopBookChapter::Intel, "the map's pages have their own chapter");
	return page.bytes;
}

void WeatherMap()
{
	constexpr std::size_t Desert = 40, Coast = 0;
	gGameExternalOptions.gfAllowRain = gGameExternalOptions.gfAllowSandStorms = gGameExternalOptions.gfAllowSnow = FALSE;
	SectorInfo[Desert].usWeather = 3;
	SectorInfo[Coast].usWeather = 77;
	CoopWeatherMap weather;
	CHECK(ReadCoopWeatherMap(MapPage(&WriteDedicatedCoopWeatherMap), weather) && !weather.changes && weather.kinds[Desert] == 3 &&
		!weather.kinds[Coast] && !weather.kinds[1], "every sector has its weather, one nobody knows is none");
	gGameExternalOptions.gfAllowSnow = TRUE;
	CHECK(ReadCoopWeatherMap(MapPage(&WriteDedicatedCoopWeatherMap), weather) && weather.changes, "snow is weather that changes");
	CHECK(MapPage(&WriteDedicatedCoopWeatherMap, false).empty() && MapPage(&WriteDedicatedCoopIntelMap, false).empty(),
		"nobody looks at the map while a sector loads");
	CHECK(MapPage(&WriteDedicatedCoopWeatherMap, false, true) == MapPage(&WriteDedicatedCoopWeatherMap) &&
		!MapPage(&WriteDedicatedCoopIntelMap, false, true).empty() &&
		MapPage(&WriteDedicatedCoopIntelMap, false, true) == MapPage(&WriteDedicatedCoopIntelMap),
		"from inside one it is the same map");
	gGameExternalOptions.gfAllowSnow = FALSE;
	SectorInfo[Desert].usWeather = SectorInfo[Coast].usWeather = 0;
}

// The intel market, where nothing is paid with money.
void Intel(Fixture& fixture)
{
	constexpr std::uint8_t Photo = 203;
	// Stock keeps the generals under the sector's number, not under the strategic map's.
	constexpr UINT16 Hill = SECTOR(5, 5);
	const auto start = [&](FLOAT intel) {
		fixture.campaign();
		gGameExternalOptions.fIntelResource = TRUE;
		LaptopSaveInfo.dIntelPool = intel;
		LaptopSaveInfo.usMapIntelFlags = 0;
		SetBookMark(INTELMARKET_BOOKMARK);
		std::fill(std::begin(gubModderLuaData), std::end(gubModderLuaData), 0);
	};
	start(100);
	CoopIntelOrder scan;
	scan.number = 6; scan.price = 49;
	CHECK(Send(CoopLaptopOrder::BuyIntel, scan).outcome == CoopBookOutcome::Stale && GetIntel() == 100, "a look has its price");
	scan.price = 50;
	CHECK(Send(CoopLaptopOrder::BuyIntel, scan, Where::Battle).outcome == CoopBookOutcome::Applied && GetIntel() == 50 &&
		LaptopSaveInfo.usMapIntelFlags == 1u << 6, "a part of the map is looked at, also during a battle");
	CHECK(Send(CoopLaptopOrder::BuyIntel, scan).outcome == CoopBookOutcome::Stale && GetIntel() == 50, "nobody pays twice for it");
	scan.number = 7; scan.what = CoopIntelOrder::AdvancedScan; scan.price = 70;
	const CoopBookAnswer poor = Send(CoopLaptopOrder::BuyIntel, scan);
	CHECK(Says(poor, CoopLaptopRefusal::Other) && !poor.text.empty() && GetIntel() == 50 && LaptopSaveInfo.usMapIntelFlags == 1u << 6,
		"what is too expensive is refused in words");
	LaptopSaveInfo.dIntelPool = 70;
	CHECK(Send(CoopLaptopOrder::BuyIntel, scan).outcome == CoopBookOutcome::Applied && GetIntel() == 0 &&
		LaptopSaveInfo.usMapIntelFlags == ((1u << 6) | (1u << 7) | (1u << 23)), "a closer look tells more");
	scan.number = 16;
	CHECK(Send(CoopLaptopOrder::BuyIntel, scan).outcome == CoopBookOutcome::Invalid, "there are sixteen parts");
	scan.number = 1; scan.price = 0;
	CHECK(Send(CoopLaptopOrder::BuyIntel, scan).outcome == CoopBookOutcome::Invalid, "nothing is free");

	// A general whom nobody found yet is on the list, whatever the hour.
	start(120);
	gStrategicStatus.usVIPsTotal = gStrategicStatus.usVIPsLeft = 1;
	StrategicMap[Hill].usFlags = ENEMY_VIP_PRESENT;
	const auto offered = [] {
		LaptopIntelOffer offers[LaptopIntelOffers];
		ReadIntelOffers(offers);
		return std::find_if(std::begin(offers), std::end(offers), [](const LaptopIntelOffer& offer) { return offer.number == 0; }) !=
			std::end(offers);
	};
	BuildIntelInfoArray();
	LaptopSaveInfo.sIntelInfoForThisHour[0] = 0;
	LaptopSaveInfo.sIntelInfoForThisHour[1] = -2;
	CHECK(offered(), "a general is on offer");
	CoopIntelMap map;
	CHECK(ReadCoopIntelMap(MapPage(&WriteDedicatedCoopIntelMap), map) && !map.at(SECTOR(5, 5)), "whom the map does not show yet");
	const CoopIntelSector* const quest = map.at(SECTOR(13, 3));
	CHECK(quest && !quest->colour && quest->symbols == std::vector<std::uint8_t>({8, 9}) &&
		quest->lines == L"Find somebody\nGr\u00FC\u00DFe\n" && quest->word == L"W" && map.sectors.size() == 1,
		"it shows what the campaign's script knows, every line of it");
	CoopIntelOrder line;
	line.what = CoopIntelOrder::Line; line.number = 0; line.text = 9; line.price = 50;
	CHECK(Send(CoopLaptopOrder::BuyIntel, line).outcome == CoopBookOutcome::Stale && GetIntel() == 120,
		"a number that means something else now is not bought");
	line.text = 8;
	CHECK(Send(CoopLaptopOrder::BuyIntel, line).outcome == CoopBookOutcome::Applied && GetIntel() == 70 &&
		(StrategicMap[Hill].usFlags & ENEMY_VIP_PRESENT_KNOWN), "the team knows where the general is");
	CHECK(ReadCoopIntelMap(MapPage(&WriteDedicatedCoopIntelMap), map) && map.sectors.size() == 2 && map.at(SECTOR(5, 5)) &&
		map.at(SECTOR(5, 5))->colour == MAP_SHADE_LT_RED && map.at(SECTOR(5, 5))->symbols == std::vector<std::uint8_t>{5} &&
		map.at(SECTOR(5, 5))->lines.size() > 1, "and sees it on the map");
	gubModderLuaData[320] = 1;
	CHECK(ReadCoopIntelMap(MapPage(&WriteDedicatedCoopIntelMap), map) && map.sectors.size() == 1 && map.at(SECTOR(5, 5)),
		"a script that fails takes nothing away from what the team found out");
	gubModderLuaData[320] = 0;
	CHECK(Send(CoopLaptopOrder::BuyIntel, line).outcome == CoopBookOutcome::Stale && GetIntel() == 70, "and pays once");
	StrategicMap[Hill].usFlags = 0;
	gStrategicStatus.usVIPsTotal = gStrategicStatus.usVIPsLeft = 0;

	start(0);
	gubModderLuaData[Photo] = PHOTOFACT_TAKEN;
	CoopPhotoOrder photo;
	photo.photo = Photo + 1;
	CHECK(Send(CoopLaptopOrder::HandInPhoto, photo).outcome == CoopBookOutcome::Stale && GetJa2CampaignEventQueue().empty(),
		"a photo nobody took is not handed in");
	photo.photo = Photo;
	CHECK(Send(CoopLaptopOrder::HandInPhoto, photo, Where::Battle).outcome == CoopBookOutcome::Applied &&
		gubModderLuaData[Photo] == PHOTOFACT_UPLOADED && Events(EVENT_INTEL_PHOTOFACT_VERIFY, Photo) == 1, "one that was is judged later");
	CHECK(Send(CoopLaptopOrder::HandInPhoto, photo).outcome == CoopBookOutcome::Stale &&
		Events(EVENT_INTEL_PHOTOFACT_VERIFY, Photo) == 1, "once");
	gGameExternalOptions.fIntelResource = FALSE;
	CHECK(Send(CoopLaptopOrder::HandInPhoto, photo).outcome == CoopBookOutcome::Invalid &&
		Send(CoopLaptopOrder::BuyIntel, line).outcome == CoopBookOutcome::Invalid, "the settings can close the market");
	gubModderLuaData[Photo] = PHOTOFACT_NONE;
}

// The World Health Organization: its data is paid once, whoever of the players asks.
// Two players at the photos of the intel market: the page of one goes on with the photo it shows.
void ShownPhoto(Fixture& fixture)
{
	fixture.campaign();
	std::fill(std::begin(gubModderLuaData), std::end(gubModderLuaData), 0);
	for (const int photo : {201, 203, 205}) gubModderLuaData[photo] = PHOTOFACT_TAKEN;
	gPhotoFactsTakenVector.clear();
	gPhotoFactsCurrentTaken = -1;
	// Without its pictures the page draws nothing.
	const UINT32 picture = std::exchange(guiMercCompareBulletImage, UINT32{0xFFFFFFFF});
	gLaptopGate.mirror = true;
	const auto shown = [] {
		++gLaptopGate.records;
		HandleIntelmarket_Sell();
		return gPhotoFactsTakenVector.empty() ? -1 : gPhotoFactsTakenVector[gPhotoFactsCurrentTaken].first;
	};
	CHECK(shown() == 201, "the first photo is shown first");
	gPhotoFactsCurrentTaken = 1;
	CHECK(shown() == 203, "the player looks at the next");
	gubModderLuaData[201] = PHOTOFACT_UPLOADED;
	CHECK(shown() == 203 && gPhotoFactsCurrentTaken == 0, "it stays when the other player hands the first one in");
	gubModderLuaData[200] = PHOTOFACT_TAKEN;
	CHECK(shown() == 203 && gPhotoFactsCurrentTaken == 1, "and when somebody takes a new one");
	gubModderLuaData[203] = PHOTOFACT_UPLOADED;
	CHECK(shown() == 205, "once it is handed in, the next is shown");
	// Single player goes by the place in the list, as ever.
	gLaptopGate.mirror = false;
	gubModderLuaData[200] = PHOTOFACT_UPLOADED; gubModderLuaData[204] = PHOTOFACT_TAKEN;
	gPhotoFactsCurrentTaken = 0;
	CHECK(shown() == 204, "without a server nothing is looked for");
	guiMercCompareBulletImage = picture;
	gPhotoFactsTakenVector.clear();
	gPhotoFactsCurrentTaken = -1;
	std::fill(std::begin(gubModderLuaData), std::end(gubModderLuaData), 0);
}

void Subscription(Fixture& fixture)
{
	fixture.campaign();
	gGameExternalOptions.fDisease = gGameExternalOptions.fDiseaseStrategic = TRUE;
	gGameExternalOptions.sDiseaseWHOSubscriptionCost = 2000;
	const auto now = [](bool subscribed, bool access, std::int32_t money) {
		return (gubFact[FACT_DISEASE_WHODATA_SUBSCRIBED] != FALSE) == subscribed &&
			(gubFact[FACT_DISEASE_WHODATA_ACCESS] != FALSE) == access && LaptopSaveInfo.iCurrentBalance == money;
	};
	CoopWhoOrder order;
	order.subscribe = true; order.price = 1999;
	CHECK(Send(CoopLaptopOrder::SubscribeWho, order).outcome == CoopBookOutcome::Stale && now(false, false, Money),
		"nobody subscribes for more than they saw");
	order.price = 2000;
	CHECK(Send(CoopLaptopOrder::SubscribeWho, order, Where::Battle).outcome == CoopBookOutcome::NotNow && now(false, false, Money),
		"money waits until the battle is over");
	CHECK(Send(CoopLaptopOrder::SubscribeWho, order).outcome == CoopBookOutcome::Applied && now(true, true, Money - 2000),
		"the first subscription is paid");
	CHECK(Send(CoopLaptopOrder::SubscribeWho, order).outcome == CoopBookOutcome::Applied && now(true, true, Money - 2000),
		"the other player's wish is fulfilled already");
	order.subscribe = false;
	CHECK(Send(CoopLaptopOrder::SubscribeWho, order).outcome == CoopBookOutcome::Applied && now(false, true, Money - 2000),
		"and ends when somebody ends it");
	order.subscribe = true; order.price = 0;
	CHECK(Send(CoopLaptopOrder::SubscribeWho, order).outcome == CoopBookOutcome::Applied && now(true, true, Money - 2000),
		"what was paid is not paid again");
	gGameExternalOptions.fDiseaseStrategic = FALSE;
	CHECK(Send(CoopLaptopOrder::SubscribeWho, order).outcome == CoopBookOutcome::Invalid, "the settings can close the site");
	gGameExternalOptions.fDisease = FALSE;
}

constexpr UINT8 FactorySector = SECTOR(13, 2);
void OpenFactory()
{
	gGameExternalOptions.fFactories = TRUE;
	NUM_FACILITY_TYPES = 2;
	gFacilityTypes[1].usFacilityFlags = 0;
	gFacilityTypes[1].ProductionData.assign(3, PRODUCTION_LINE{});
	gFacilityLocations[FactorySector][1].fFacilityHere = TRUE;
	StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(FactorySector)].fEnemyControlled = FALSE;
	std::fill(std::begin(gubModderLuaData), std::end(gubModderLuaData), 0);
}
void CloseFactory()
{
	gGameExternalOptions.fFactories = FALSE;
	gFacilityTypes[1].ProductionData.clear();
	gFacilityLocations[FactorySector][1].fFacilityHere = FALSE;
	NUM_FACILITY_TYPES = 0;
	std::fill(std::begin(gubModderLuaData), std::end(gubModderLuaData), 0);
}

void Factories(Fixture& fixture)
{
	fixture.campaign();
	OpenFactory();
	// The second line runs and has worked for forty minutes.
	gubModderLuaData[301] = 41;
	CoopFactoriesOrder order;
	order.lines = {{FactorySector, 1, 0, true}, {FactorySector, 1, 1, true}};
	CHECK(Send(CoopLaptopOrder::SwitchFactories, order, Where::Battle).outcome == CoopBookOutcome::Applied && gubModderLuaData[300] == 1 &&
		gubModderLuaData[301] == 41, "a line starts, and one that runs keeps what it has made");
	order.lines = {{FactorySector, 1, 1, false}, {FactorySector, 1, 2, true}};
	CHECK(Send(CoopLaptopOrder::SwitchFactories, order).outcome == CoopBookOutcome::Stale && gubModderLuaData[301] == 41,
		"what the campaign's script does not allow stays off, and nothing else changes");
	order.lines.pop_back();
	CHECK(Send(CoopLaptopOrder::SwitchFactories, order).outcome == CoopBookOutcome::Applied && gubModderLuaData[300] == 1 &&
		gubModderLuaData[301] == 0, "a line stops");
	order.lines = {{FactorySector, 1, 3, true}};
	CHECK(Send(CoopLaptopOrder::SwitchFactories, order).outcome == CoopBookOutcome::Invalid, "a line that is not there is none");
	order.lines = {{SECTOR(5, 5), 1, 0, true}};
	CHECK(Send(CoopLaptopOrder::SwitchFactories, order).outcome == CoopBookOutcome::Invalid, "nor is a factory");
	order.lines = {{FactorySector, 1, 0, false}};
	StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(FactorySector)].fEnemyControlled = TRUE;
	CHECK(Send(CoopLaptopOrder::SwitchFactories, order).outcome == CoopBookOutcome::Stale && gubModderLuaData[300] == 1,
		"nobody works for the players in a lost sector");
	StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(FactorySector)].fEnemyControlled = FALSE;
	gGameExternalOptions.fFactories = FALSE;
	CHECK(Send(CoopLaptopOrder::SwitchFactories, order).outcome == CoopBookOutcome::Invalid, "the settings can close them all");
	CloseFactory();
}

void OpenRoster()
{
	gGameExternalOptions.fIndividualMilitia = TRUE;
	gIndividualMilitiaVector.clear();
	for (UINT32 id = 1; id <= 2; ++id)
	{
		MILITIA militia;
		militia.id = id; militia.flagmask = 0;
		militia.origin = MO_ARULCO; militia.originsector = militia.sector = FactorySector; militia.age = 30;
		militia.militiarank = GREEN_MILITIA; militia.bodytype = REGMALE; militia.skin = militia.hair = 0;
		militia.forename = militia.surname = militia.callsign = 0;
		militia.healthratio = 100.0f; militia.kills = militia.assists = 0; militia.promotionpoints = 0.0f;
		gIndividualMilitiaVector.push_back(militia);
	}
	SectorInfo[FactorySector].ubNumberOfCivsAtLevel[GREEN_MILITIA] = 2;
	StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(FactorySector)].fEnemyControlled = FALSE;
}
void CloseRoster()
{
	gGameExternalOptions.fIndividualMilitia = FALSE;
	gIndividualMilitiaVector.clear();
	SectorInfo[FactorySector].ubNumberOfCivsAtLevel[GREEN_MILITIA] = 0;
}

void Roster(Fixture& fixture)
{
	fixture.campaign();
	OpenRoster();
	const auto there = [] { return SectorInfo[FactorySector].ubNumberOfCivsAtLevel[GREEN_MILITIA]; };
	CoopMilitiaDismissOrder order;
	order.militia = 2;
	CHECK(Send(CoopLaptopOrder::DismissMilitia, order, Where::Battle).outcome == CoopBookOutcome::NotNow && there() == 2,
		"nobody goes home in a battle");
	StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(FactorySector)].fEnemyControlled = TRUE;
	const CoopBookAnswer held = Send(CoopLaptopOrder::DismissMilitia, order);
	CHECK(Says(held, CoopLaptopRefusal::Other) && !held.text.empty() && there() == 2, "nor through the army");
	StrategicMap[SECTOR_INFO_TO_STRATEGIC_INDEX(FactorySector)].fEnemyControlled = FALSE;
	CHECK(Send(CoopLaptopOrder::DismissMilitia, order).outcome == CoopBookOutcome::Applied && there() == 1 &&
		(gIndividualMilitiaVector[1].flagmask & MILITIAFLAG_FIRED) && gIndividualMilitiaVector[1].history.size() == 1 &&
		!gIndividualMilitiaVector[0].flagmask, "one of them is dismissed, and it is written down");
	CHECK(Send(CoopLaptopOrder::DismissMilitia, order).outcome == CoopBookOutcome::Stale && there() == 1, "once");
	order.militia = 3;
	CHECK(Send(CoopLaptopOrder::DismissMilitia, order).outcome == CoopBookOutcome::Invalid && there() == 1, "nobody has that number");
	gGameExternalOptions.fIndividualMilitia = FALSE;
	order.militia = 1;
	CHECK(Send(CoopLaptopOrder::DismissMilitia, order).outcome == CoopBookOutcome::Invalid && there() == 1,
		"without the setting the militia have no names");
	CloseRoster();
}

void Seen(Fixture& fixture)
{
	fixture.campaign();
	const CoopLaptopMemory before = RememberCoopLaptop();
	CHECK(CoopLaptopSeenSince(before).empty(), "nothing happened yet");
	LaptopSaveInfo.fNewMercsAvailableAtMercSite = FALSE; LaptopSaveInfo.ubPlayerBeenToMercSiteStatus = 1;
	SetBookMark(AIM_BOOKMARK);
	const CoopLaptopSeenOrder seen = CoopLaptopSeenSince(before);
	CHECK(seen.told == CoopLaptopSeenOrder::NewMercs && seen.mercVisits == 1 && seen.bookmarks == 1u << AIM_BOOKMARK &&
		!seen.removedBookmarks && seen.mourned.empty(), "a visit is what the pages remember of it");
	fixture.campaign();
	CHECK(Send(CoopLaptopOrder::Seen, seen, Where::Battle).outcome == CoopBookOutcome::Applied &&
		!LaptopSaveInfo.fNewMercsAvailableAtMercSite && LaptopSaveInfo.ubPlayerBeenToMercSiteStatus == 1 &&
		LaptopSaveInfo.iBookMarkList[0] == AIM_BOOKMARK, "and the server remembers it for everyone");
	CoopLaptopSeenOrder old;
	old.mercVisits = 0; old.mourned = {AimMerc};
	CHECK(Send(CoopLaptopOrder::Seen, old).outcome == CoopBookOutcome::Applied &&
		LaptopSaveInfo.ubPlayerBeenToMercSiteStatus == 1 && !gMercProfiles[AimMerc].ubMiscFlags3, "the living are not mourned");

	// Stock's laptop takes the mark of a site away that its own settings do not have.
	const auto marked = [](INT32 bookmark) {
		return std::count(std::begin(LaptopSaveInfo.iBookMarkList), std::end(LaptopSaveInfo.iBookMarkList), bookmark) == 1;
	};
	CoopLaptopSeenOrder closed;
	closed.removedBookmarks = 1u << INTELMARKET_BOOKMARK;
	SetBookMark(INTELMARKET_BOOKMARK);
	gGameExternalOptions.fIntelResource = TRUE;
	CHECK(Send(CoopLaptopOrder::Seen, closed).outcome == CoopBookOutcome::Applied && marked(INTELMARKET_BOOKMARK),
		"one player's settings close no site of the campaign");
	gGameExternalOptions.fIntelResource = FALSE;
	CHECK(Send(CoopLaptopOrder::Seen, closed).outcome == CoopBookOutcome::Applied && !marked(INTELMARKET_BOOKMARK) &&
		marked(AIM_BOOKMARK), "the server's do");
}

// What the pages asked the server for.
class Asked final : public LaptopOrders
{
public:
	std::vector<std::string> orders;
	LaptopReply reply = nullptr;
	void readMail(INT32, UINT32) override { orders.push_back("read"); }
	void deleteMail(INT32, UINT32) override { orders.push_back("delete"); }
	void readFile(UINT8, UINT32) override { orders.push_back("file"); }
	void leaveAimMessage(UINT8) override { orders.push_back("message"); }
	void annoyAimMerc(UINT8) override { orders.push_back("annoy"); }
	bool hireAim(const LaptopAimHire&, LaptopReply then) override { return ask("aim", then); }
	bool openMercAccount(LaptopReply then) override { return ask("account", then); }
	bool payMercs(LaptopReply then) override { return ask("pay", then); }
	bool hireMerc(UINT8, bool, UINT8, LaptopReply then) override { return ask("merc", then); }
	bool hireImp(const ImpCharacter&, INT32, LaptopReply then) override { return ask("imp", then); }
	bool insure(UINT8, INT32, INT32, LaptopReply then) override { return ask("insure", then); }
	bool orderFromBobbyRay(UINT16, UINT8, INT32, LaptopReply then) override { return ask("bobby ray", then); }
	bool sendFlowers(const LaptopFlowers&, LaptopReply then) override { return ask("flowers", then); }
	bool hirePmcTeam(UINT8, UINT8, UINT8, INT32, LaptopReply then) override { return ask("company", then); }
	bool buyIntelScan(UINT8, bool, INT32, LaptopReply then) override { return ask("scan", then); }
	bool buyIntelOffer(const LaptopIntelOffer&, LaptopReply then) override { return ask("intel", then); }
	bool handInPhoto(UINT8, LaptopReply then) override { return ask("photo", then); }
	bool subscribeWho(bool, INT32, LaptopReply then) override { return ask("subscribe", then); }
	void switchFactories(const std::vector<LaptopFactorySwitch>& lines) override
	{
		orders.push_back(lines.size() == 1 && lines[0].sector == FactorySector && lines[0].facility == 1 && !lines[0].line &&
			lines[0].on ? "factory" : "other factories");
	}
	bool dismissMilitia(UINT32 militia, LaptopReply then) override { return ask(militia == 1 ? "dismiss" : "another", then); }
	void explain(LaptopAnswer) override { orders.push_back("explain"); }

private:
	bool ask(const char* what, LaptopReply then) { orders.push_back(what); reply = then; return true; }
};

struct Copy
{
	std::array<Bytes, CoopCampaignSectionCount> sections;
	Copy()
	{
		for (std::size_t i = 0; i < sections.size(); ++i)
			CHECK(CaptureCoopCampaignSection(static_cast<CoopCampaignSection>(i), sections[i]), "the copy is read");
	}
	bool same(const char* what) const
	{
		const Copy now;
		for (std::size_t i = 0; i < sections.size(); ++i)
			if (now.sections[i] != sections[i])
			{
				std::printf("%s changed section %u\n", what, static_cast<unsigned>(i));
				return false;
			}
		return true;
	}
};

// Everything in the engine that a page could change the campaign with, on a client.
void NothingHappensOnACopy(Fixture& fixture)
{
	fixture.campaign();
	LaptopSaveInfo.gubPlayersMercAccountStatus = MERC_ACCOUNT_VALID;
	CoopAimHireOrder hire;
	hire.profile = AimMerc; hire.days = 7; hire.price = 600;
	CHECK(Send(CoopLaptopOrder::HireAim, hire).outcome == CoopBookOutcome::Applied, "someone is on the team");
	OpenFactory();
	OpenRoster();
	gGameExternalOptions.fIntelResource = TRUE;
	LaptopSaveInfo.dIntelPool = 100;
	gPMCData = {};
	gPMCData.usRegularsAvailable = 3;
	Asked asked;
	gLaptopGate.mirror = true;
	gLaptopGate.orders = &asked;
	const Copy before;
	const std::size_t events = GetJa2CampaignEventQueue().size();
	const auto quiet = [&](const char* what, const std::function<void()>& run, const char* order)
	{
		asked.orders.clear();
		run();
		CHECK(before.same(what) && GetJa2CampaignEventQueue().size() == events && !Hired(MercMerc), what);
		CHECK(order ? asked.orders.size() == 1 && asked.orders[0] == order : asked.orders.empty(), what);
	};
	quiet("money", [] { AddTransactionToPlayersBook(PURCHASED_FLOWERS, 0, GetWorldTotalMin(), -100); }, nullptr);
	quiet("history", [] {
		AddHistoryToPlayersLog(HISTORY_SETTLED_ACCOUNTS_AT_MERC, 1, GetWorldTotalMin(), -1, -1);
		SetHistoryFact(HISTORY_QUEST_FINISHED, 1, GetWorldTotalMin(), 9, 1);
	}, nullptr);
	quiet("mail", [] { AddEmail(10, 2, 5, GetWorldTotalMin(), -1, -1, TYPE_EMAIL_EMAIL_EDT); }, nullptr);
	quiet("files", [] { (void)AddFilesToPlayersLog(ELGIN_BACKGROUND, 5, 0, nullptr, nullptr); }, nullptr);
	quiet("facts", [] { SetFactTrue(117); }, nullptr);
	quiet("events", [] { AddStrategicEvent(EVENT_DAY3_ADD_EMAIL_FROM_SPECK, GetWorldTotalMin() + 60, 0); }, nullptr);
	quiet("hiring", [] {
		MERC_HIRE_STRUCT merc{};
		merc.ubProfileID = MercMerc; merc.iTotalContractLength = 1; merc.uiTimeTillMercArrives = GetWorldTotalMin() + 60;
		CHECK(HireMerc(&merc) == MERC_HIRE_FAILED, "a client hires nobody itself");
	}, nullptr);
	quiet("a new game", [] { CHECK(!InitNewGame(FALSE), "a client starts no campaign"); }, nullptr);
	quiet("a save", [] {
		std::wstring name = L"copy";
		CHECK(!SaveGame(1, name.data()), "a client saves no campaign");
	}, nullptr);

	// The pages of the florist, the company and the intel market, as their buttons leave them.
	GUI_BUTTON button{};
	const auto press = [&](void (*callback)(GUI_BUTTON*, INT32), INT32 id) {
		button.IDNum = id;
		button.uiFlags = BUTTON_CLICKED_ON;
		callback(&button, MSYS_CALLBACK_REASON_LBUTTON_UP);
	};
	gDestinationTable.clear();
	for (auto& destination : gPostalService.LookupDestinationList()) gDestinationTable.push_back(&destination);
	gCurrentlySelectedFlowerLocation = 1;
	quiet("flowers", [&] { press(&BtnFlowerOrderSendButtonCallback, 1); }, "flowers");
	gDestinationTable.clear();
	quiet("flowers for nowhere", [&] { press(&BtnFlowerOrderSendButtonCallback, 1); }, nullptr);

	std::wstring place = L"a place";
	std::vector<std::pair<INT16, STR16>> places{{static_cast<INT16>(SECTOR(13, 2)), place.data()}}, parts{{6, place.data()}};
	DropDownTemplate<DROPDOWNNR_PMC_LOCATION>::getInstance().SetEntries(places);
	std::iota(std::begin(gPMCButton), std::end(gPMCButton), 1);
	quiet("a company of nobody", [&] { press(&PMCTeamHireCallback, 5); }, nullptr);
	quiet("one more of the company", [&] { press(&PMCButtonCallback, 1); }, nullptr);
	quiet("the company's team", [&] { press(&PMCTeamHireCallback, 5); }, "company");
	quiet("one fewer", [&] { press(&PMCButtonCallback, 2); press(&PMCTeamHireCallback, 5); }, nullptr);
	std::fill(std::begin(gPMCButton), std::end(gPMCButton), -1);
	DropDownTemplate<DROPDOWNNR_PMC_LOCATION>::getInstance().ClearEntries();

	DropDownTemplate<DROPDOWN_INTEL_BUY>::getInstance().SetEntries(parts);
	std::iota(std::begin(gIntelBuyButton), std::end(gIntelBuyButton), 1);
	quiet("a look at the map", [&] { press(&IntelBuyButtonCallback, 1); }, "scan");
	quiet("a closer look", [&] { press(&IntelBuyButtonCallback, 2); }, "scan");
	std::fill(std::begin(gIntelBuyButton), std::end(gIntelBuyButton), -1);
	DropDownTemplate<DROPDOWN_INTEL_BUY>::getInstance().ClearEntries();
	const LaptopIntelOffer general{0, 8, 50}, sold{-1, 7, 0}, dear{1, 9, 5000};
	sIntelInfo[0] = general; sIntelInfo[1] = sold;
	MOUSE_REGION line{};
	const auto click = [&](INT32 number) {
		MSYS_SetRegionUserData(&line, 0, number);
		BuyLinkRegionCallBack(&line, MSYS_CALLBACK_REASON_LBUTTON_UP);
	};
	quiet("something to know", [&] { click(0); }, "intel");
	quiet("what is sold", [&] { click(1); }, nullptr);
	sIntelInfo[1] = dear;
	quiet("what is too dear, and no line at all", [&] { click(1); click(2); click(-1); }, nullptr);
	std::fill(std::begin(sIntelInfo), std::end(sIntelInfo), LaptopIntelOffer{});
	gPhotoFactsTakenVector.assign(1, {203, place.data()});
	gPhotoFactsCurrentTaken = 0;
	std::iota(std::begin(gIntelSellButton), std::end(gIntelSellButton), 1);
	quiet("a photo", [&] { press(&IntelSellButtonCallback, 3); }, "photo");
	gPhotoFactsTakenVector.clear();
	quiet("no photo", [&] { press(&IntelSellButtonCallback, 3); }, nullptr);
	std::fill(std::begin(gIntelSellButton), std::end(gIntelSellButton), -1);

	quiet("a subscription", [] { SelectLinkRegionCallBack_WHO_Contract(nullptr, MSYS_CALLBACK_REASON_LBUTTON_UP); }, "subscribe");
	quiet("a switch of a factory", [] { FilterProductionData(); callbacktoggle(0); }, nullptr);
	quiet("the page of the factories left", [] { WriteAlteredProductionData(); }, "factory");
	quiet("a switch turned back", [] { callbacktoggle(0); WriteAlteredProductionData(); }, nullptr);
	quiet("a dismissal", [] {
		gusCurrentMilitia = 1;
		MilitiaPersonalDataTableFireConfirmationCallback(MSG_BOX_RETURN_YES);
	}, "dismiss");
	quiet("a dismissal thought over", [] { MilitiaPersonalDataTableFireConfirmationCallback(MSG_BOX_RETURN_NO); }, nullptr);
	quiet("the account paid", [] {
		giMercTotalContractCharge = 400;
		MercAuthorizePaymentMessageBoxCallBack(MSG_BOX_RETURN_YES);
	}, "pay");
	quiet("a M.E.R.C. hire", [] { CHECK(!MercFilesHireMerc(MercMerc), "the page waits for the server"); }, "merc");
	CHECK(asked.reply != nullptr, "and hears the answer");
	guiCurrentLaptopMode = LAPTOP_MODE_MERC_FILES;
	if (asked.reply) asked.reply(LaptopAnswer::Done, 5000);
	CHECK(guiCurrentLaptopMode == LAPTOP_MODE_MERC && LaptopSaveInfo.sLastHiredMerc.iIdOfMerc == MercMerc &&
		LaptopSaveInfo.sLastHiredMerc.uiArrivalTime == 5000, "with which stock's pages go on");

	// The same comparison watches the installed game's client (full_engine_coop_installed_laptop.py).
	const auto compare = [&](CoopCampaignSection section) {
		return CompareLaptopCopy(section, before.sections[static_cast<std::size_t>(section)]);
	};
	LaptopSaveInfo.fVisitedBookmarkAlready[AIM_BOOKMARK] = TRUE;
	pEmailList->fRead = TRUE;
	const auto laptop = compare(CoopCampaignSection::Laptop), mail = compare(CoopCampaignSection::Mail);
	CHECK(!laptop.campaign && laptop.visit && !mail.campaign && mail.visit == 1 && compare(CoopCampaignSection::Profiles).none() &&
		LaptopSaveInfo.sLastHiredMerc.iIdOfMerc == MercMerc && pEmailList->fRead, "a visit leaves only its own marks");
	--LaptopSaveInfo.iCurrentBalance;
	++gMercProfiles[MercMerc].bMercStatus;
	CHECK(compare(CoopCampaignSection::Laptop).campaign && compare(CoopCampaignSection::Profiles).campaign, "and more is seen");
	gLaptopGate = {};
	gGameExternalOptions.fIntelResource = FALSE;
	gPMCData = {};
	CloseRoster();
	CloseFactory();
}
}

int main()
{
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "the game starts");
	if (failures) return 1;
	Fixture fixture;
	GetJa2SoldierRepository().initializeSlots(); ResetJa2TacticalActorRosters();
	gbPlayerNum = OUR_TEAM;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{17};
	gTacticalStatus.fDidGameJustStart = FALSE; gGameExternalOptions.ubGameMaximumNumberOfPlayerVehicles = 2;
	gGameExternalOptions.fShowCamouflageFaces = FALSE; gGameExternalOptions.autoSaveOnAssertionFailure = FALSE;
	gsMercArriveSectorX = 9; gsMercArriveSectorY = 1;
	Nonsense(fixture);
	Mail(fixture);
	Files(fixture);
	Aim(fixture);
	Merc(fixture);
	Imp(fixture);
	FirstTeam(fixture);
	BesideAWonSector(fixture);
	ShopAndFlowers(fixture);
	FlowersForTheQueen(fixture);
	Company(fixture);
	Intel(fixture);
	ShownPhoto(fixture);
	WeatherMap();
	Subscription(fixture);
	Factories(fixture);
	Roster(fixture);
	Seen(fixture);
	NothingHappensOnACopy(fixture);
	if (!failures) std::puts("native co-op laptop orders: all right");
	return failures ? 1 : 0;
}
