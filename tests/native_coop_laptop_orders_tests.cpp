// Stock's laptop between a co-op client and the server, on stock's own functions, actors
// and private ledger files: what an order does on the server, what it refuses, and that a
// page of a client changes nothing of its copy but asks the server.
#include "types.h"
#include "Animation Data.h"
#include "BobbyRGuns.h"
#include "BobbyRMailOrder.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "CampaignStats.h"
#include "CharProfile.h"
#include "CoopCampaignSectionData.h"
#include "CoopImpOrder.h"
#include "CoopLaptopSeen.h"
#include "DedicatedCoopCampaignStart.h"
#include "DedicatedCoopLaptopOrders.h"
#include "DedicatedCoopMercOwners.h"
#include "DedicatedCoopMissionBootstrap.h"
#include "Dialogue Control.h"
#include "email.h"
#include "FileMan.h"
#include "files.h"
#include "finances.h"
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
#include "Interface.h"
#include "Item Types.h"
#include "laptop.h"
#include "LaptopGate.h"
#include "LaptopSave.h"
#include "MemMan.h"
#include "Merc Hiring.h"
#include "mercs.h"
#include "mercs Account.h"
#include "MessageBoxScreen.h"
#include "Overhead.h"
#include "Queen Command.h"
#include "Quests.h"
#include "SaveLoadGame.h"
#include "Soldier Palette.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "strategic.h"
#include "TacticalActor.h"
#include "TacticalActorLifecycle.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "vobject.h"
#include "World Tile Map.h"
#include "worlddef.h"

#include <Multiplayer/CoopCampaignStart.h>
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
	for (unsigned kind = 0; kind <= static_cast<unsigned>(CoopLaptopOrder::SendFlowers); ++kind)
		CHECK(Run(static_cast<CoopLaptopOrder>(kind), Bytes(700, 0xFF)).outcome == CoopBookOutcome::Invalid, "noise is no order");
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
	flowers.price = 100; flowers.destination = 1;
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Applied &&
		LaptopSaveInfo.iCurrentBalance == Money - 100 && LaptopSaveInfo.uiFlowerOrderNumber > 1000, "flowers are paid");
	flowers.price = Money;
	CHECK(Says(Send(CoopLaptopOrder::SendFlowers, flowers), CoopLaptopRefusal::NoMoney), "if there is money");
	flowers.price = -1;
	CHECK(Send(CoopLaptopOrder::SendFlowers, flowers).outcome == CoopBookOutcome::Invalid, "nobody is paid for flowers");

	CoopBobbyRayOrder cart;
	cart.items.push_back({1, 0, 1, false});
	LaptopSaveInfo.fBobbyRSiteCanBeAccessed = FALSE;
	CHECK(Send(CoopLaptopOrder::BuyFromBobbyRay, cart).outcome == CoopBookOutcome::Invalid, "a closed shop sells nothing");
	LaptopSaveInfo.fBobbyRSiteCanBeAccessed = TRUE; cart.destination = 60000;
	gGameExternalOptions.ubBobbyRayMaxPurchaseAmount = 10;
	CHECK(Send(CoopLaptopOrder::BuyFromBobbyRay, cart).outcome == CoopBookOutcome::Invalid &&
		LaptopSaveInfo.iCurrentBalance == Money - 100, "nor one that delivers nowhere");

	CoopInsuranceOrder insurance;
	insurance.profile = AimMerc; insurance.days = 7; insurance.price = 1000;
	CHECK(Send(CoopLaptopOrder::Insure, insurance).outcome == CoopBookOutcome::Stale, "who is not hired is not insured");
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
	bool sendFlowers(UINT16, INT32, bool, LaptopReply then) override { return ask("flowers", then); }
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
	Seen(fixture);
	NothingHappensOnACopy(fixture);
	if (!failures) std::puts("native co-op laptop orders: all right");
	return failures ? 1 : 0;
}
