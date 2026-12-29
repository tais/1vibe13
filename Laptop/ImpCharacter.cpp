#include "ImpCharacter.h"

#include "Animation Data.h"
#include "CharProfile.h"
#include "finances.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "history.h"
#include "IMP Compile Character.h"
#include "IMP Confirm.h"
#include "IMP Gear Entrance.h"
#include "IMP Gear.h"
#include "IMP MainPage.h"
#include "IMP Portraits.h"
#include "ImpCreationStateModel.h"
#include "Interface.h"
#include "Item Types.h"
#include "Items.h"
#include "LaptopSave.h"
#include "Merc Hiring.h"
#include "Soldier Palette.h"
#include "Soldier Profile.h"
#include "email.h"
#include "Overhead.h"
#include "strategic.h"

#include <algorithm>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <map>

extern INT32 SkillsList[ATTITUDE_LIST_SIZE];
extern INT32 iLastElementInSkillsList;
extern INT16 gsMercArriveSectorX, gsMercArriveSectorY;
extern std::map<UINT16, UINT8> gIMPGearSelectedItems;
void HandleMercStatsForChangesInFace();
void GiveItemsToPC(UINT8 ubProfileId);

namespace
{
using Stats = std::array<INT8 MERCPROFILESTRUCT::*, 10>;
constexpr std::size_t HealthStat = 0, MechanicalStat = 8;
const Stats& StatFields()
{
	static const Stats fields{&MERCPROFILESTRUCT::bLifeMax, &MERCPROFILESTRUCT::bAgility, &MERCPROFILESTRUCT::bStrength,
		&MERCPROFILESTRUCT::bDexterity, &MERCPROFILESTRUCT::bWisdom, &MERCPROFILESTRUCT::bLeadership,
		&MERCPROFILESTRUCT::bMarksmanship, &MERCPROFILESTRUCT::bMedical, &MERCPROFILESTRUCT::bMechanical,
		&MERCPROFILESTRUCT::bExplosive};
	return fields;
}
using Person = std::array<INT8 MERCPROFILESTRUCT::*, 9>;
const Person& PersonFields()
{
	// The tenth is bSexist, which has no sign.
	static const Person fields{&MERCPROFILESTRUCT::bRace, &MERCPROFILESTRUCT::bNationality, &MERCPROFILESTRUCT::bAppearance,
		&MERCPROFILESTRUCT::bAppearanceCareLevel, &MERCPROFILESTRUCT::bRefinement,
		&MERCPROFILESTRUCT::bRefinementCareLevel, &MERCPROFILESTRUCT::bHatedNationality,
		&MERCPROFILESTRUCT::bHatedNationalityCareLevel, &MERCPROFILESTRUCT::bRacist};
	return fields;
}

std::string Palette(const PaletteRepID& name)
{
	return std::string(name, std::find(std::begin(name), std::end(name), '\0'));
}

// Only a colour the campaign knows: nobody could be shown to the players with another one,
// and the server stops over a person in a sector whom it cannot show.
bool KnownPalette(const std::string& value)
{
	UINT8 index = 0;
	return !value.empty() && GetPaletteRepIndexFromID(value.c_str(), &index);
}

void SetPalette(PaletteRepID& name, const std::string& value)
{
	UINT8 index = 0;
	if (GetPaletteRepIndexFromID(value.c_str(), &index))
		std::copy(std::begin(gpPalRep[index].ID), std::end(gpPalRep[index].ID), name);
}

bool NameFits(const std::wstring& value, std::size_t room) { return !value.empty() && value.size() < room; }

void SetName(CHAR16* name, std::size_t room, const std::wstring& value)
{
	std::fill_n(name, room, L'\0');
	std::copy_n(value.begin(), (std::min)(value.size(), room - 1), name);
}

INT32 GearPrice(const std::vector<ImpCharacter::Gear>& gear)
{
	INT32 price = 0;
	for (const ImpCharacter::Gear& item : gear) price += item.count * Item[item.item].usPrice;
	return price;
}

INT32 Price(const ImpCharacter& character)
{
	const INT32 gear = character.choseGear ? GearPrice(character.gear) - gGameExternalOptions.iIMPProfileCost : 0;
	return GetProfileCost(FALSE, FALSE) + (std::max)(0, gear);
}

// All of it is asked before the profile is touched: a profile that is put back does not get
// everything back (its type is left out), and the place would be lost for the campaign.
bool Possible(const ImpCharacter& character)
{
	if (!NameFits(character.fullName, NAME_LENGTH) || !NameFits(character.nickname, NICKNAME_LENGTH) ||
		!KnownPalette(character.hair) || !KnownPalette(character.skin) ||
		!KnownPalette(character.pants) || !KnownPalette(character.vest)) return false;
	if (std::any_of(character.stats.begin(), character.stats.end(), [](UINT8 stat) { return stat > 100; }) ||
		character.stats[HealthStat] < OKLIFE || character.level < 1 || character.level > 10 ||
		!IsSelectableIMPPortraitForGender(character.portrait, character.male) ||
		character.bodyType > REGFEMALE || (character.bodyType == REGFEMALE) == character.male) return false;
	// What the campaign does not know would be read past its table.
	const int characters = gGameOptions.fNewTraitSystem ? static_cast<int>(NUM_CHAR_TRAITS) : static_cast<int>(NUM_ATTITUDES);
	if (character.disability < 0 || character.disability >= NUM_DISABILITIES || character.background >= NUM_BACKGROUND ||
		character.character < 0 || character.character >= characters) return false;
	if (std::any_of(character.traits.begin(), character.traits.end(),
		[](INT8 trait) { return trait < 0 || trait >= NUM_SKILLTRAITS_NT; })) return false;
	return std::all_of(character.gear.begin(), character.gear.end(), [](const ImpCharacter::Gear& item) {
		return item.item != NOTHING && item.item < gMAXITEMS_READ && item.count && item.status && item.status <= 100;
	});
}

void WriteProfile(const ImpCharacter& character, MERCPROFILESTRUCT& profile)
{
	profile.initialize();
	SetName(profile.zName, NAME_LENGTH, character.fullName);
	SetName(profile.zNickname, NICKNAME_LENGTH, character.nickname);
	SetPalette(profile.HAIR, character.hair);
	SetPalette(profile.SKIN, character.skin);
	SetPalette(profile.PANTS, character.pants);
	SetPalette(profile.VEST, character.vest);
	profile.bSex = character.male ? MALE : FEMALE;
	for (std::size_t i = 0; i < character.stats.size(); ++i)
		profile.*StatFields()[i] = static_cast<INT8>(character.stats[i]);
	profile.bLife = profile.bLifeMax;
	profile.bDisability = character.disability;
	if (gGameOptions.fNewTraitSystem) profile.bCharacterTrait = character.character;
	else profile.bAttitude = character.character;
	// A saved character may come from a campaign with the other traits, which has more of them.
	const int known = gGameOptions.fNewTraitSystem ? static_cast<int>(NUM_SKILLTRAITS_NT) : static_cast<int>(NUM_SKILLTRAITS_OT);
	std::transform(character.traits.begin(), character.traits.end(), std::begin(profile.bSkillTraits),
		[&](INT8 trait) { return trait < known ? trait : static_cast<INT8>(NO_SKILLTRAIT_NT); });
	profile.usBackground = character.background;
	for (std::size_t i = 0; i < PersonFields().size(); ++i) profile.*PersonFields()[i] = character.person[i];
	profile.bSexist = static_cast<UINT8>(character.person.back());
	profile.usVoiceIndex = character.voice;
	profile.Type = PROFILETYPE_IMP;
	// IMP Compile Character.cpp
	profile.ubNeedForSleep = 7;
	profile.bExpLevel = static_cast<INT8>(character.level);
	profile.bMercStatus = 0;
	profile.ubFaceIndex = character.portrait;
	profile.ubBodyType = character.bodyType;
	profile.uiBodyTypeSubFlags = character.badass ? 1 : 0;
	std::fill(std::begin(profile.usApproachFactor), std::end(profile.usApproachFactor), 100);
	profile.uiBlinkFrequency = 3000;
	profile.uiExpressionFrequency = 2000;
	std::fill(std::begin(profile.bBuddy), std::end(profile.bBuddy), 255);
	std::fill(std::begin(profile.bHated), std::end(profile.bHated), 255);
	profile.bLearnToLike = 255;
	profile.bLearnToHate = 255;
}
}

void ReadImpFromProfile(const MERCPROFILESTRUCT& profile, INT32 portrait, ImpCharacter& character)
{
	character = {};
	character.fullName.assign(profile.zName, std::find(profile.zName, profile.zName + NAME_LENGTH, L'\0'));
	character.nickname.assign(profile.zNickname, std::find(profile.zNickname, profile.zNickname + NICKNAME_LENGTH, L'\0'));
	character.male = profile.bSex == MALE;
	for (std::size_t i = 0; i < character.stats.size(); ++i)
		character.stats[i] = static_cast<UINT8>(profile.*StatFields()[i]);
	character.level = static_cast<UINT8>(profile.bExpLevel);
	character.disability = profile.bDisability;
	character.character = gGameOptions.fNewTraitSystem ? profile.bCharacterTrait : profile.bAttitude;
	std::copy(std::begin(profile.bSkillTraits), std::end(profile.bSkillTraits), character.traits.begin());
	character.background = profile.usBackground;
	for (std::size_t i = 0; i < PersonFields().size(); ++i) character.person[i] = profile.*PersonFields()[i];
	character.person.back() = static_cast<INT8>(profile.bSexist);
	character.portrait = static_cast<UINT8>(portrait);
	character.bodyType = static_cast<UINT8>(profile.ubBodyType);
	character.badass = profile.uiBodyTypeSubFlags != 0;
	character.voice = profile.usVoiceIndex;
	character.hair = Palette(profile.HAIR);
	character.skin = Palette(profile.SKIN);
	character.pants = Palette(profile.PANTS);
	character.vest = Palette(profile.VEST);
	character.choseGear = true;
	for (std::size_t slot = 0; slot < profile.inv.size(); ++slot)
		if (profile.inv[slot] != NOTHING)
			character.gear.push_back({static_cast<UINT16>(profile.inv[slot]), static_cast<UINT8>(profile.bInvStatus[slot]),
				static_cast<UINT8>((std::max)(1, static_cast<int>(profile.bInvNumber[slot])))});
}

bool ReadFinishedImp(ImpCharacter& character)
{
	const INT32 slot = GetFreeIMPSlot(-1);
	if (slot == -1) return false;
	// Stock works the character out in the profile itself; here that is only a draft. The
	// list of skills grows with every try, so it goes back as well.
	const LaptopImpModel::ScopedRollback<MERCPROFILESTRUCT> profile(gMercProfiles[slot]);
	const LaptopImpModel::ScopedRollback<INT32> index(LaptopSaveInfo.iIMPIndex);
	std::array<INT32, ATTITUDE_LIST_SIZE> skills{};
	std::copy(std::begin(SkillsList), std::end(SkillsList), skills.begin());
	const INT32 skillCount = iLastElementInSkillsList;
	const bool made = CreateACharacterFromPlayerEnteredStats(slot) != FALSE;
	if (made)
	{
		HandleMercStatsForChangesInFace();
		gMercProfiles[slot].clearInventory();
		ReadImpFromProfile(gMercProfiles[slot], iPortraitNumber, character);
		character.choseGear = IsIMPGearUsed() != FALSE;
		if (character.choseGear)
			for (const auto& [item, count] : gIMPGearSelectedItems) character.gear.push_back({item, 100, count});
	}
	std::copy(skills.begin(), skills.end(), std::begin(SkillsList));
	iLastElementInSkillsList = skillCount;
	return made;
}

ImpHire HireFinishedImp(const ImpCharacter& character, INT32 price, INT32& profileId)
{
	if (!Possible(character)) return ImpHire::Invalid;
	const INT32 slot = GetFreeIMPSlot(-1);
	if (slot == -1) return ImpHire::NoSlot;
	if (NumberOfMercsOnPlayerTeam() >= OUR_TEAM_SIZE_NO_VEHICLE) return ImpHire::TeamFull;
	const INT32 cost = Price(character);
	if (cost > price) return ImpHire::PriceChanged;
	if (LaptopSaveInfo.iCurrentBalance < cost) return ImpHire::NoMoney;

	LaptopImpModel::ScopedRollback<MERCPROFILESTRUCT> profileBefore(gMercProfiles[slot]);
	LaptopImpModel::ScopedRollback<INT32> indexBefore(LaptopSaveInfo.iIMPIndex);
	MERCPROFILESTRUCT& profile = gMercProfiles[slot];
	WriteProfile(character, profile);
	LaptopSaveInfo.iIMPIndex = slot;
	const UINT8 id = static_cast<UINT8>(slot);
	if (character.choseGear)
		for (const ImpCharacter::Gear& item : character.gear)
			MakeProfileInvItemAnySlot(&profile, item.item, item.status, item.count);
	else
	{
		// Stock asks its page how well the character knows machines; nobody was on that page here.
		const LaptopImpModel::ScopedRollback<INT32> page(iMechanical);
		iMechanical = character.stats[MechanicalStat];
		GiveItemsToPC(id);
	}
	const IMP_VALUES& face = gIMPValues[character.portrait];
	SetProfileFaceData(id, static_cast<UINT8>(face.PortraitId), face.uiEyeXPositions, face.uiEyeYPositions,
		face.uiMouthXPositions, face.uiMouthYPositions);

	MERC_HIRE_STRUCT hire{};
	hire.ubProfileID = id;
	hire.sSectorX = gsMercArriveSectorX;
	hire.sSectorY = gsMercArriveSectorY;
	hire.fUseLandingZoneForArrival = TRUE;
	hire.fCopyProfileItemsOver = TRUE;
	// For good.
	hire.iTotalContractLength = -1;
	hire.ubInsertionCode = INSERTION_CODE_ARRIVING_GAME;
	hire.uiTimeTillMercArrives = GetMercArrivalTimeOfDay();
	const INT8 hired = HireMerc(&hire);
	if (hired == MERC_HIRE_OVER_PLAYER_LIMIT) return ImpHire::TeamFull;
	if (hired != MERC_HIRE_OK) return ImpHire::Failed;
	profileBefore.Commit();
	indexBefore.Commit();

	const UINT32 now = GetWorldTotalMin();
	LaptopSaveInfo.fIMPCompletedFlag = TRUE;
	AddTransactionToPlayersBook(IMP_PROFILE, character.saved ? 0 : id, now, -cost);
	AddHistoryToPlayersLog(HISTORY_CHARACTER_GENERATED, 0, now, -1, -1);
	if (!character.saved) AddEmail(IMP_EMAIL_PROFILE_RESULTS, IMP_EMAIL_PROFILE_RESULTS_LENGTH, IMP_PROFILE_RESULTS, now, slot, -1,
		TYPE_EMAIL_EMAIL_EDT);
	// Stock tells nobody where their own character lands.
	LaptopSaveInfo.sLastHiredMerc.iIdOfMerc = -1;
	profileId = slot;
	return ImpHire::Done;
}
