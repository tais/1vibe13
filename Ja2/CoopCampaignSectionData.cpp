#include "types.h"
#include "CoopCampaignSectionData.h"

#include "aim.h"
#include "CampaignStats.h"
#include "email.h"
#include "FileMan.h"
#include "files.h"
#include "finances.h"
#include "GameSettings.h"
#include "GameVersion.h"
#include "history.h"
#include "Intelmarket.h"
#include "Item Types.h"
#include "LaptopGate.h"
#include "LaptopSave.h"
#include "MemMan.h"
#include "Merc Hiring.h"
#include "mercs.h"
#include "MilitiaInterface.h"
#include "Overhead.h"
#include "PMC.h"
#include "PostalService.h"
#include "Quests.h"
#include "SaveLoadGame.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Strategic Status.h"
#include "Strategic Town Loyalty.h"
#include "strategic.h"
#include "strategicmap.h"
#include "TacticalActor.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>

extern CPostalService gPostalService;
// Quests.cpp: what the scripts of the campaign remember, such as the photos for the intel market.
extern INT32 gubModderLuaData[MODDER_LUA_DATA_MAX];

using CoopSession::CoopBookReader;
using CoopSession::CoopBookWriter;
using CoopSession::CoopCampaignSection;

namespace
{
using Bytes = std::vector<std::uint8_t>;

// Written as it lies in memory: only bytes and whole numbers, laid out the same everywhere.
static_assert(std::is_trivially_copyable_v<GAME_OPTIONS> && std::is_trivially_copyable_v<STRATEGIC_STATUS>);

// Stock's savers write to a file; here the file is memory.
template <class Save>
bool CaptureFile(Bytes& bytes, Save&& save)
{
	const HWFILE file = FileCreateMemory();
	if (!file) return false;
	if (save(file) && FileTakeMemory(file, bytes)) return true;
	FileClose(file);
	return false;
}

template <class Load>
bool LoadFile(const std::uint8_t* bytes, std::size_t size, Load&& load)
{
	const HWFILE file = FileOpenMemory(bytes, static_cast<UINT32>(size));
	if (!file) return false;
	// The loaders ask which version of a save game they read: this one's.
	const UINT32 version = guiCurrentSaveGameVersion;
	guiCurrentSaveGameVersion = SAVE_GAME_VERSION;
	const bool loaded = load(file) && FileCheckEndOfFile(file);
	guiCurrentSaveGameVersion = version;
	FileClose(file);
	return loaded;
}

// The ledgers of the laptop are files of the running campaign.
bool CaptureLedger(const char* name, Bytes& bytes)
{
	const STR path = const_cast<STR>(name);
	bytes.clear();
	if (!FileExists(path)) return true;
	const HWFILE file = FileOpen(path, FILE_ACCESS_READ, FALSE);
	if (!file) return false;
	const UINT32 size = FileGetSize(file);
	UINT32 done = 0;
	bytes.resize(size);
	const bool read = !size || (FileRead(file, bytes.data(), size, &done) && done == size);
	FileClose(file);
	return read;
}

bool LoadLedger(const char* name, const Bytes& bytes)
{
	const HWFILE file = FileOpen(const_cast<STR>(name), FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS, FALSE);
	if (!file) return false;
	UINT32 done = 0;
	const bool written = bytes.empty() ||
		(FileWrite(file, bytes.data(), static_cast<UINT32>(bytes.size()), &done) && done == bytes.size());
	FileClose(file);
	return written;
}

// Which sectors the enemy holds, as stock's map colours them too: Bobby Ray's form warns
// before a parcel goes to one of them.
template <class Row>
void EverySectorRow(Row&& row)
{
	for (INT16 y = 1; y <= 16; ++y) row(&StrategicMap[CALCULATE_STRATEGIC_INDEX(1, y)]);
}

void CaptureWorld(CoopBookWriter& write)
{
	write.raw(gubQuest, sizeof(gubQuest));
	write.raw(gubFact, sizeof(gubFact));
	write.raw(reinterpret_cast<const std::uint8_t*>(&gStrategicStatus), sizeof(gStrategicStatus));
	write.i16(gsMercArriveSectorX);
	write.i16(gsMercArriveSectorY);
	write.u8(gTacticalStatus.fDidGameJustStart ? 1 : 0);
	EverySectorRow([&](const StrategicMapElement* sectors) {
		unsigned held = 0;
		for (unsigned x = 0; x < 16; ++x) held |= sectors[x].fEnemyControlled ? 1u << x : 0u;
		write.u16(static_cast<std::uint16_t>(held));
	});
	// Worked out from sectors, towns and mines that a client does not have.
	write.i32(GetProjectedTotalDailyIncome());
	write.i32(GetProjectedExpenses());
}

bool LoadWorld(const Bytes& bytes)
{
	CoopBookReader read(bytes);
	auto status = std::make_unique<STRATEGIC_STATUS>();
	std::vector<std::uint8_t> quests(sizeof(gubQuest)), facts(sizeof(gubFact));
	(void)read.raw(quests.data(), quests.size());
	(void)read.raw(facts.data(), facts.size());
	(void)read.raw(reinterpret_cast<std::uint8_t*>(status.get()), sizeof(*status));
	const INT16 arriveX = read.i16(), arriveY = read.i16();
	const bool justStarted = read.flag();
	std::array<std::uint16_t, 16> held{};
	for (std::uint16_t& row : held) row = read.u16();
	const INT32 income = read.i32(), expenses = read.i32();
	if (!read.done()) return false;
	std::copy(quests.begin(), quests.end(), gubQuest);
	std::copy(facts.begin(), facts.end(), gubFact);
	gStrategicStatus = *status;
	gsMercArriveSectorX = arriveX;
	gsMercArriveSectorY = arriveY;
	gTacticalStatus.fDidGameJustStart = justStarted ? TRUE : FALSE;
	auto row = held.begin();
	EverySectorRow([&](StrategicMapElement* sectors) {
		for (unsigned x = 0; x < 16; ++x) sectors[x].fEnemyControlled = (*row >> x) & 1 ? TRUE : FALSE;
		++row;
	});
	// The place of everything abroad. A new game gives it to the enemy, so that the form asks
	// before a parcel goes to Austin.
	StrategicMap[CALCULATE_STRATEGIC_INDEX(0, 0)].fEnemyControlled = TRUE;
	gLaptopGate.projectedIncome = income;
	gLaptopGate.projectedExpenses = expenses;
	return true;
}

// Which mercs A.I.M. and M.E.R.C. show, and in which order.
void CaptureAvailability(CoopBookWriter& write)
{
	write.u8(MAX_NUMBER_MERCS);
	write.raw(AimMercArray, NUM_PROFILES);
	write.u8(NUMBER_OF_MERCS);
	write.u8(LAST_MERC_ID);
	write.u8(NUMBER_OF_BAD_MERCS);
	write.raw(gubMercArray, NUM_PROFILES);
	for (const CONTITION_FOR_MERC_AVAILABLE& row : gConditionsForMercAvailability)
	{
		write.u16(row.usMoneyPaid); write.u16(row.usDay); write.u8(row.ubMercArrayID); write.u8(row.uiIndex);
		write.u8(row.ProfilId); write.u8(row.NewMercsAvailable); write.u8(row.StartMercsAvailable);
		write.u8(row.MercBio); write.u8(row.Drunk); write.u8(row.uiAlternateIndex);
	}
}

bool LoadAvailability(const Bytes& bytes)
{
	CoopBookReader read(bytes);
	std::vector<UINT8> aim(NUM_PROFILES), speck(NUM_PROFILES);
	std::vector<CONTITION_FOR_MERC_AVAILABLE> rows(NUM_PROFILES);
	const UINT8 aimCount = read.u8();
	(void)read.raw(aim.data(), aim.size());
	const UINT8 speckCount = read.u8(), speckLast = read.u8(), speckBad = read.u8();
	(void)read.raw(speck.data(), speck.size());
	for (CONTITION_FOR_MERC_AVAILABLE& row : rows)
	{
		row.usMoneyPaid = read.u16(); row.usDay = read.u16(); row.ubMercArrayID = read.u8(); row.uiIndex = read.u8();
		row.ProfilId = read.u8(); row.NewMercsAvailable = read.u8(); row.StartMercsAvailable = read.u8();
		row.MercBio = read.u8(); row.Drunk = read.u8(); row.uiAlternateIndex = read.u8();
	}
	if (!read.done()) return false;
	MAX_NUMBER_MERCS = aimCount;
	std::copy(aim.begin(), aim.end(), AimMercArray);
	NUMBER_OF_MERCS = speckCount; LAST_MERC_ID = speckLast; NUMBER_OF_BAD_MERCS = speckBad;
	std::copy(speck.begin(), speck.end(), gubMercArray);
	std::copy(rows.begin(), rows.end(), gConditionsForMercAvailability);
	return true;
}

// Where somebody is who never worked for the players, is for the players to find out: no
// page of the laptop shows it.
class HiddenPlace
{
public:
	explicit HiddenPlace(MERCPROFILESTRUCT& profile) : profile_(profile), x_(profile.sSectorX), y_(profile.sSectorY),
		grid_(profile.sGridNo), z_(profile.bSectorZ)
	{
		if (profile.Type == PROFILETYPE_AIM || profile.Type == PROFILETYPE_MERC || profile.Type == PROFILETYPE_IMP) return;
		profile.sSectorX = profile.sSectorY = 0;
		profile.sGridNo = 0;
		profile.bSectorZ = 0;
	}
	~HiddenPlace()
	{
		profile_.sSectorX = x_; profile_.sSectorY = y_;
		profile_.sGridNo = grid_; profile_.bSectorZ = z_;
	}
	HiddenPlace(const HiddenPlace&) = delete;
	HiddenPlace& operator=(const HiddenPlace&) = delete;

private:
	MERCPROFILESTRUCT& profile_;
	const decltype(MERCPROFILESTRUCT::sSectorX) x_, y_;
	const decltype(MERCPROFILESTRUCT::sGridNo) grid_;
	const decltype(MERCPROFILESTRUCT::bSectorZ) z_;
};

bool LoadProfiles(const Bytes& bytes)
{
	// Assigning a profile leaves some fields behind, so they are read twice: once to
	// see that all of them are right, then into their places.
	const auto trial = std::make_unique<MERCPROFILESTRUCT>();
	return LoadFile(bytes.data(), bytes.size(), [&](HWFILE file) {
		for (unsigned i = 0; i < NUM_PROFILES; ++i)
			if (!trial->Load(file, false, false, true)) return false;
		return true;
	}) && LoadFile(bytes.data(), bytes.size(), [](HWFILE file) {
		return std::all_of(gMercProfiles, gMercProfiles + NUM_PROFILES,
			[&](MERCPROFILESTRUCT& profile) { return profile.Load(file, false, false, true) != FALSE; });
	});
}

// Stock saves mail with this platform's wide characters; here every field is written.
// In the order of the mails' numbers: a player may sort the list as they like.
void CaptureMail(CoopBookWriter& write)
{
	std::vector<const Email*> mails;
	for (EmailPtr mail = pEmailList; mail; mail = mail->Next) mails.push_back(mail);
	std::sort(mails.begin(), mails.end(), [](const Email* a, const Email* b) { return a->iId < b->iId; });
	write.u16(static_cast<std::uint16_t>(mails.size()));
	for (const Email* const mail : mails)
	{
		write.text(mail->pSubject, MAIL_STRING_SIZE - 1);
		write.u16(mail->usOffset); write.u16(mail->usLength); write.u8(mail->ubSender);
		write.u32(mail->iDate); write.i32(mail->iId);
		write.i32(mail->iFirstData); write.u32(mail->uiSecondData); write.i32(mail->iThirdData);
		write.i32(mail->iFourthData); write.u32(mail->uiFifthData); write.u32(mail->uiSixData);
		write.i32(mail->iCurrentIMPPosition); write.i16(mail->iCurrentShipmentDestinationID);
		write.u8(mail->EmailVersion); write.u32(mail->EmailType);
		// fNew only says whether this player's list showed it yet, so it stays out.
		write.flag(mail->fRead != FALSE);
	}
}

struct MailListDeleter
{
	void operator()(Email* mail) const noexcept
	{
		while (mail)
		{
			Email* const next = mail->Next;
			if (mail->pSubject) MemFree(mail->pSubject);
			MemFree(mail);
			mail = next;
		}
	}
};

// Stock leaves the mails where the player sorted them and puts a new one at the end.
Email* InTheShownOrder(Email* list) noexcept
{
	Email* first = nullptr;
	Email* last = nullptr;
	const auto take = [&](Email* mail) {
		(mail->Prev ? mail->Prev->Next : list) = mail->Next;
		if (mail->Next) mail->Next->Prev = mail->Prev;
		mail->Prev = last;
		mail->Next = nullptr;
		(last ? last->Next : first) = mail;
		last = mail;
	};
	for (const Email* shown = pEmailList; shown; shown = shown->Next)
	{
		Email* mail = list;
		while (mail && (mail->iId != shown->iId || mail->iDate != shown->iDate)) mail = mail->Next;
		if (mail) take(mail);
	}
	while (list) take(list);
	return first;
}

bool LoadMail(const Bytes& bytes)
{
	CoopBookReader read(bytes);
	const std::size_t count = read.count(50);
	if (!read.ok() || count > EMAIL_VAL) return false;
	std::unique_ptr<Email, MailListDeleter> list;
	Email* tail = nullptr;
	for (std::size_t i = 0; i < count; ++i)
	{
		const std::wstring subject = read.text(MAIL_STRING_SIZE - 1);
		Email* const mail = static_cast<Email*>(MemAlloc(sizeof(Email)));
		if (!mail) return false;
		std::memset(mail, 0, sizeof(Email));
		if (tail) tail->Next = mail;
		else list.reset(mail);
		mail->Prev = tail;
		tail = mail;
		mail->pSubject = static_cast<CHAR16*>(MemAlloc((subject.size() + 1) * sizeof(CHAR16)));
		if (!mail->pSubject) return false;
		std::copy_n(subject.c_str(), subject.size() + 1, mail->pSubject);
		mail->usOffset = read.u16(); mail->usLength = read.u16(); mail->ubSender = read.u8();
		mail->iDate = read.u32(); mail->iId = read.i32();
		mail->iFirstData = read.i32(); mail->uiSecondData = read.u32(); mail->iThirdData = read.i32();
		mail->iFourthData = read.i32(); mail->uiFifthData = read.u32(); mail->uiSixData = read.u32();
		mail->iCurrentIMPPosition = read.i32(); mail->iCurrentShipmentDestinationID = read.i16();
		mail->EmailVersion = read.u8(); mail->EmailType = read.u32();
		mail->fRead = read.flag() ? TRUE : FALSE;
		mail->fNew = TRUE;
		if (!read.ok() || mail->iId < 0 || mail->iId >= EMAIL_VAL) return false;
	}
	if (!read.done()) return false;
	list.reset(InTheShownOrder(list.release()));
	if (!ReplaceEmailListFromSavedGame(list.get())) return false;
	(void)list.release();
	// The table stock keeps beside the list, by the mail's number.
	std::fill(gEmailT, gEmailT + EMAIL_VAL, EMAIL_TYPE{});
	for (EmailPtr mail = pEmailList; mail; mail = mail->Next)
	{
		gEmailT[mail->iId].EmailVersion = mail->EmailVersion;
		gEmailT[mail->iId].EmailType = mail->EmailType;
	}
	return true;
}

// The private military company, as stock saves it, and where its people can land: a client
// does not know which sectors are quiet.
bool CaptureCompany(CoopBookWriter& write)
{
	const std::vector<UINT8> sectors = PMCLandingSectors();
	write.u8(static_cast<std::uint8_t>(sectors.size()));
	write.raw(sectors.data(), sectors.size());
	Bytes company;
	if (!CaptureFile(company, [](HWFILE file) { return SavePMC(file) != FALSE; })) return false;
	write.raw(company.data(), company.size());
	return true;
}

bool LoadCompany(const Bytes& bytes)
{
	const std::size_t count = bytes.empty() ? 0 : bytes[0];
	if (bytes.size() < 1 + count) return false;
	const PMCGlobalData company = gPMCData;
	const std::vector<PMCReinforcesHireEvent> teams = gPMCHiringEvents;
	if (!LoadFile(bytes.data() + 1 + count, bytes.size() - 1 - count,
		[](HWFILE file) { return LoadPMC(file) != FALSE; }))
	{
		gPMCData = company;
		gPMCHiringEvents = teams;
		return false;
	}
	gLaptopGate.pmcSectors.assign(bytes.begin() + 1, bytes.begin() + 1 + static_cast<std::ptrdiff_t>(count));
	return true;
}

// What the intel market offers this hour, and the state of the photos to hand in.
void CaptureIntel(CoopBookWriter& write)
{
	LaptopIntelOffer offers[LaptopIntelOffers];
	ReadIntelOffers(offers);
	for (const LaptopIntelOffer& offer : offers)
	{
		write.i16(offer.number); write.u8(offer.text); write.i32(offer.price);
	}
	for (const INT32 value : gubModderLuaData) write.i32(value);
	// The page of the factories asks the script, and the people of the town.
	for (const TOWN_LOYALTY& town : gTownLoyalty) write.u8(town.ubRating);
}

bool LoadIntel(const Bytes& bytes)
{
	// Stock's list has room for 128 things to find out, and words for these.
	constexpr std::int16_t MostIntel = 128;
	constexpr std::uint8_t LastIntelText = 14;
	CoopBookReader read(bytes);
	std::array<LaptopIntelOffer, LaptopIntelOffers> offers;
	for (LaptopIntelOffer& offer : offers)
	{
		offer.number = read.i16(); offer.text = read.u8(); offer.price = read.i32();
		if (offer.number < -2 || offer.number >= MostIntel || offer.text > LastIntelText) return false;
	}
	std::vector<INT32> values(MODDER_LUA_DATA_MAX);
	for (INT32& value : values) value = read.i32();
	std::array<UINT8, MAX_TOWNS> loyalty{};
	for (UINT8& rating : loyalty) rating = read.u8();
	if (!read.done()) return false;
	gLaptopGate.intelOffers = offers;
	std::copy(values.begin(), values.end(), gubModderLuaData);
	for (std::size_t town = 0; town < loyalty.size(); ++town) gTownLoyalty[town].ubRating = loyalty[town];
	return true;
}

// What stock's campaign history tells of the battles. This machine's own limit of reports
// is for its saved games; how many the campaign keeps is the server's to say.
bool LoadBattles(const Bytes& bytes)
{
	Campaign_Stats stats;
	const INT16 limit = std::exchange(gGameExternalOptions.usReportsToLoad, INT16(-1));
	const bool loaded = LoadFile(bytes.data(), bytes.size(), [&](HWFILE file) { return stats.Load(file) != FALSE; });
	gGameExternalOptions.usReportsToLoad = limit;
	if (!loaded) return false;
	gCampaignStats = std::move(stats);
	return true;
}

// The militia one by one, as stock saves them, and where they may be dismissed: a client
// does not know which sectors are quiet.
bool CaptureMilitia(CoopBookWriter& write)
{
	for (unsigned sector = 0; sector < 256; sector += 8)
	{
		unsigned mayLeave = 0;
		for (unsigned bit = 0; bit < 8 && gGameExternalOptions.fIndividualMilitia; ++bit)
			mayLeave |= MilitiaMayLeaveSector(static_cast<UINT8>(sector + bit)) ? 1u << bit : 0u;
		write.u8(static_cast<std::uint8_t>(mayLeave));
	}
	Bytes roster;
	if (!CaptureFile(roster, [](HWFILE file) { return SaveIndividualMilitiaData(file) != FALSE; })) return false;
	write.raw(roster.data(), roster.size());
	return true;
}

bool LoadMilitia(const Bytes& bytes)
{
	constexpr std::size_t SectorBytes = 32;
	if (bytes.size() < SectorBytes) return false;
	std::vector<MILITIA> before;
	before.swap(gIndividualMilitiaVector);
	bool good = LoadFile(bytes.data() + SectorBytes, bytes.size() - SectorBytes,
		[](HWFILE file) { return LoadIndividualMilitiaData(file) != FALSE; });
	// Stock finds one by the place in the list, and their name by where they come from.
	for (std::size_t i = 0; good && i < gIndividualMilitiaVector.size(); ++i)
	{
		const MILITIA& militia = gIndividualMilitiaVector[i];
		good = militia.id == i + 1 && militia.origin < MO_MAX && militia.militiarank < MAX_MILITIA_LEVELS;
	}
	if (!good)
	{
		before.swap(gIndividualMilitiaVector);
		return false;
	}
	std::bitset<256> mayLeave;
	for (std::size_t sector = 0; sector < mayLeave.size(); ++sector)
		mayLeave[sector] = ((bytes[sector / 8] >> (sector % 8)) & 1u) != 0;
	gLaptopGate.militiaMayLeave = mayLeave;
	++gLaptopGate.roster;
	return true;
}

// The soldier table the mercs of the section were put into. A battle's view binds a table
// of its own (FullEngineCoopClientPresentationActorProxyBank.cpp), which is not theirs.
Ja2SoldierRepository* loadedInto = nullptr;

void Clear(Ja2SoldierRepository& soldiers)
{
	for (std::size_t slot = 0; slot < soldiers.capacity(); ++slot)
		if (soldiers.record(slot).roster().active()) soldiers.record(slot).initialize();
	// Every load adds the contents of the mercs' packs to this list.
	LBEArray.clear();
}

// The player's team as stock saves it, one record a slot.
bool CaptureMercs(CoopBookWriter& write)
{
	Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();
	const std::size_t first = gTacticalStatus.Team[OUR_TEAM].bFirstID.i, last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	std::vector<std::size_t> slots;
	for (std::size_t slot = first; slot <= last && slot < soldiers.capacity(); ++slot)
		if (soldiers.record(slot).roster().active()) slots.push_back(slot);
	write.u16(static_cast<std::uint16_t>(slots.size()));
	for (const std::size_t slot : slots)
	{
		Bytes record;
		if (!CaptureFile(record, [&](HWFILE file) { return SaveTacticalActor(file, soldiers.record(slot)) != FALSE; }))
			return false;
		write.u16(static_cast<std::uint16_t>(slot));
		write.u32(static_cast<std::uint32_t>(record.size()));
		write.raw(record.data(), record.size());
	}
	return true;
}

bool LoadMercs(const Bytes& bytes)
{
	Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();
	const std::size_t last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	CoopBookReader read(bytes);
	const std::size_t count = read.count(6);
	std::vector<std::pair<std::size_t, Bytes>> records(count);
	for (auto& [slot, record] : records)
	{
		slot = read.u16();
		const std::size_t size = read.u32();
		if (!read.ok() || size > bytes.size() || slot > last || slot >= soldiers.capacity()) return false;
		record.resize(size);
		(void)read.raw(record.data(), size);
	}
	if (!read.done()) return false;
	UnloadCoopCampaignMercs();
	Clear(soldiers);
	loadedInto = &soldiers;
	for (const auto& [slot, record] : records)
	{
		TacticalActor& actor = soldiers.record(slot);
		if (!LoadFile(record.data(), record.size(), [&](HWFILE file) { return LoadTacticalActor(file, actor) != FALSE; }))
		{
			UnloadCoopCampaignMercs();
			return false;
		}
		// What only lives while the game runs, as stock's loader leaves it.
		actor.pendingItem().reset();
		actor.keyRing().reset();
		actor.palette().reset();
		actor.renderBindings().reset();
		actor.renderBindings().faceIndex() = -1;
		actor.strategicPath().reset();
	}
	return true;
}
}

void UnloadCoopCampaignMercs()
{
	if (loadedInto) Clear(*std::exchange(loadedInto, nullptr));
}

bool CaptureCoopCampaignSection(CoopCampaignSection section, std::vector<std::uint8_t>& bytes)
{
	CoopBookWriter write;
	switch (section)
	{
		case CoopCampaignSection::Options:
			write.raw(reinterpret_cast<const std::uint8_t*>(&gGameOptions), sizeof(gGameOptions));
			break;
		case CoopCampaignSection::World: CaptureWorld(write); break;
		case CoopCampaignSection::Availability: CaptureAvailability(write); break;
		case CoopCampaignSection::Shipments:
			return CaptureFile(bytes, [](HWFILE file) { return gPostalService.SaveShipmentListToSaveGameFile(file) != FALSE; });
		case CoopCampaignSection::Laptop:
			return CaptureFile(bytes, [](HWFILE file) { return SaveLaptopInfoToSavedGame(file) != FALSE; });
		case CoopCampaignSection::Profiles:
			return CaptureFile(bytes, [](HWFILE file) {
				return std::all_of(gMercProfiles, gMercProfiles + NUM_PROFILES,
					[&](MERCPROFILESTRUCT& profile) {
						const HiddenPlace hidden(profile);
						return profile.Save(file) != FALSE;
					});
			});
		case CoopCampaignSection::Mail: CaptureMail(write); break;
		case CoopCampaignSection::Finances: return CaptureLedger(FINANCES_DATA_FILE, bytes);
		case CoopCampaignSection::History: return CaptureLedger(HISTORY_DATA_FILE, bytes);
		case CoopCampaignSection::Files: return CaptureLedger(FILES_DAT_FILE, bytes);
		case CoopCampaignSection::Mercs: if (!CaptureMercs(write)) return false; break;
		case CoopCampaignSection::Company: if (!CaptureCompany(write)) return false; break;
		case CoopCampaignSection::Intel: CaptureIntel(write); break;
		case CoopCampaignSection::Battles:
			return CaptureFile(bytes, [](HWFILE file) { return gCampaignStats.Save(file) != FALSE; });
		case CoopCampaignSection::Militia: if (!CaptureMilitia(write)) return false; break;
		case CoopCampaignSection::Count: return false;
	}
	bytes = write.bytes();
	return true;
}

bool LoadCoopCampaignSection(CoopCampaignSection section, const std::vector<std::uint8_t>& bytes)
{
	switch (section)
	{
		case CoopCampaignSection::Options:
			if (bytes.size() != sizeof(gGameOptions)) return false;
			std::memcpy(&gGameOptions, bytes.data(), sizeof(gGameOptions));
			return true;
		case CoopCampaignSection::World: return LoadWorld(bytes);
		case CoopCampaignSection::Availability: return LoadAvailability(bytes);
		case CoopCampaignSection::Shipments:
			return LoadFile(bytes.data(), bytes.size(),
				[](HWFILE file) { return gPostalService.LoadShipmentListFromSaveGameFile(file) != FALSE; });
		case CoopCampaignSection::Laptop:
			return LoadFile(bytes.data(), bytes.size(),
				[](HWFILE file) { return LoadLaptopInfoFromSavedGame(file) != FALSE; });
		case CoopCampaignSection::Profiles: return LoadProfiles(bytes);
		case CoopCampaignSection::Mail: return LoadMail(bytes);
		case CoopCampaignSection::Finances: return LoadLedger(FINANCES_DATA_FILE, bytes);
		case CoopCampaignSection::History: return LoadLedger(HISTORY_DATA_FILE, bytes);
		case CoopCampaignSection::Files: return LoadLedger(FILES_DAT_FILE, bytes);
		case CoopCampaignSection::Mercs: return LoadMercs(bytes);
		case CoopCampaignSection::Company: return LoadCompany(bytes);
		case CoopCampaignSection::Intel: return LoadIntel(bytes);
		case CoopCampaignSection::Battles: return LoadBattles(bytes);
		case CoopCampaignSection::Militia: return LoadMilitia(bytes);
		case CoopCampaignSection::Count: break;
	}
	return false;
}
