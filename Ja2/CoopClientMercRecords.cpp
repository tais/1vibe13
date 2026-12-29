#include "CoopClientMercRecords.h"

#include "CoopClientBook.h"
#include "CoopItemRecords.h"

#include "faces.h"
#include "GameSettings.h"
#include "Interface Panels.h"
#include "Isometric Utils.h"
#include "Overhead Types.h"
#include "Soldier Inventory.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "Timer Control.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>

using CoopSession::CoopBookChapter;
using CoopSession::CoopBookPage;
using CoopSession::CoopItem;
using CoopSession::CoopItemPocket;
using CoopSession::CoopMercItems;
using CoopSession::CoopMercSheet;

namespace
{
// Which page this was: another session of the server counts its pages from the start again.
struct Seen
{
	std::uint64_t session = 0, revision = 0;
	Seen() = default;
	explicit Seen(const CoopBookPage* page) noexcept : session(page ? page->sessionEpoch : 0), revision(page ? page->revision : 0) {}
	bool operator!=(const Seen& other) const noexcept { return session != other.session || revision != other.revision; }
};
}

struct CoopClientMercRecords::Entry
{
	bool known = false;
	CoopMercSheet sheet;
	CoopMercItems items;
	Seen sheetSeen;
	std::array<Seen, CoopSession::CoopItemPagesPerMerc> itemsSeen{};
	UINT32 itemsSince = 0;    // when the first of them came

	// What is on the soldier now, or waits here for the next one.
	bool dressed = false;
	std::array<CoopItem, CoopSession::MaximumCoopMercSlots> worn;
	SoldierInventory inventory;
	INT32 face = -1;
	bool faceless = false;    // no picture of this face: not asked for again
	SoldierUiPresentationComponent ui;
	INT32 flashTimer = 0, panelTimer = 0;
	// A stat's change is told by the server's clock; its colour runs on this client's.
	std::array<std::uint32_t, CoopSession::CoopMercStats> changedThere{}, changedHere{};
};

struct CoopClientMercRecords::State
{
	std::array<Entry, CoopSession::MaximumCoopSheetMercs> entries;
};

namespace
{
using Timer = SoldierTimingComponent::Timer;

TacticalActor* SoldierOf(TacticalEntityId merc) noexcept
{
	auto& repository = GetJa2SoldierRepository();
	if (!merc.valid() || merc.slot >= repository.capacity()) return nullptr;
	TacticalActor* const soldier = repository.resolve(merc.slot);
	return soldier && soldier->roster().active() && soldier->identity().incarnation() == merc.incarnation ? soldier : nullptr;
}

template <std::size_t Size, class To>
void PutName(const std::wstring& from, To (&to)[Size]) noexcept
{
	std::size_t i = 0;
	for (; i + 1 < Size && i < from.size(); ++i) to[i] = static_cast<To>(from[i]);
	for (; i < Size; ++i) to[i] = 0;
}

// The faces and stock's tooltips ask the profile.
void PutProfile(const CoopMercSheet& sheet) noexcept
{
	if (sheet.profile >= NUM_PROFILES) return;
	MERCPROFILESTRUCT& profile = gMercProfiles[sheet.profile];
	// The client reads no profiles from its files: stock's loader also starts a campaign.
	if (sheet.made) profile.Type = PROFILETYPE_IMP;
	profile.ubFaceIndex = sheet.face;
	profile.usEyesX = sheet.facePlaces[0];
	profile.usEyesY = sheet.facePlaces[1];
	profile.usMouthX = sheet.facePlaces[2];
	profile.usMouthY = sheet.facePlaces[3];
	PutName(sheet.name, profile.zNickname);
	PutName(sheet.fullName, profile.zName);
	// Stock's own for a character somebody made (IMP Compile Character.cpp).
	if (profile.uiBlinkFrequency < 2000) profile.uiBlinkFrequency = 3000;
	if (profile.uiExpressionFrequency == 0) profile.uiExpressionFrequency = 2000;
	if (!sheet.full) return;
	// Stock divides by it to draw how far the next level is.
	profile.bExpLevel = (std::max<std::int8_t>)(sheet.stats[CoopMercSheet::Level], 1);
	profile.sExpLevelGain = sheet.gains[CoopMercSheet::Level];
	profile.sLifeGain = sheet.gains[CoopMercSheet::Health];
	profile.sStrengthGain = sheet.gains[CoopMercSheet::Strength];
	profile.sDexterityGain = sheet.gains[CoopMercSheet::Dexterity];
	profile.sAgilityGain = sheet.gains[CoopMercSheet::Agility];
	profile.sWisdomGain = sheet.gains[CoopMercSheet::Wisdom];
	profile.sLeadershipGain = sheet.gains[CoopMercSheet::Leadership];
	profile.sMarksmanshipGain = sheet.gains[CoopMercSheet::Marksmanship];
	profile.sExplosivesGain = sheet.gains[CoopMercSheet::Explosives];
	profile.sMedicalGain = sheet.gains[CoopMercSheet::Medical];
	profile.sMechanicGain = sheet.gains[CoopMercSheet::Mechanical];
	profile.usBackground = sheet.background;
	for (std::size_t i = 0; i < std::size(profile.bSkillTraits) && i < sheet.traits.size(); ++i)
		profile.bSkillTraits[i] = static_cast<INT8>(sheet.traits[i]);
	if (!sheet.made) return;
	profile.bSex = static_cast<INT8>(sheet.sex);
	profile.bDisability = sheet.disability;
	profile.bAttitude = sheet.attitude;
	profile.bCharacterTrait = sheet.character;
}

// What the picture of the battle does not say. Life, breath and place are on it.
void PutSheet(const CoopMercSheet& sheet, const std::array<std::uint32_t, CoopSession::CoopMercStats>& changed,
	TacticalActor& soldier) noexcept
{
	// Who rides is put on the soldier with the vehicle, by whoever draws them.
	soldier.status().set(sheet.status & ~static_cast<std::uint32_t>(SOLDIER_DRIVER | SOLDIER_PASSENGER));
	soldier.vitals().bleeding() = sheet.bleeding;
	soldier.morale().morale() = sheet.morale;
	soldier.assignment().current() = sheet.assignment;
	soldier.assignment().previous() = sheet.previousAssignment;
	if (sheet.asleep) soldier.assignment().fallAsleep(); else soldier.assignment().wakeUp();
	soldier.service().providerCount() = sheet.aidProviders;
	if (sheet.aidPartner == CoopSession::CoopMercNobody) soldier.service().finishProviding();
	else soldier.service().beginProvidingTo(SoldierID{static_cast<UINT16>(sheet.aidPartner)});
	soldier.animationActivity().hitPhase() = sheet.hit;
	// The panel only asks whether the two differ.
	soldier.pathing().finalDestinationGrid() = sheet.moving ? -1 : soldier.position().gridNo();
	// The stance button then goes by the animation, which the picture of the battle has.
	soldier.animationIntent().clearDesiredHeight();
	soldier.perception().blindnessTurns() = sheet.blinded ? 1 : 0;
	soldier.skillState().counter(SOLDIER_COUNTER_SPOTTER) = sheet.spotting ? 1 : 0;
	soldier.featureFlags().primaryFlags() = sheet.features;
	soldier.featureFlags().secondaryFlags() = sheet.moreFeatures;
	soldier.awareness().opponentCount() = sheet.enemiesSeen;
	soldier.movement().setStealth(sheet.stealth != 0);
	soldier.attackSelection().weaponMode() = sheet.weaponMode;
	soldier.attackSelection().scopeMode() = sheet.scopeMode;
	soldier.employment().mercenaryType() = sheet.mercenaryType;
	soldier.condition().foodLevel() = sheet.food;
	soldier.condition().drinkLevel() = sheet.drink;
	soldier.targeting().lastGridNo() = NOWHERE;
	if (!sheet.full) return;

	soldier.targeting().lastGridNo() = sheet.lastTarget >= 0 && sheet.lastTarget < MAX_MAP_POS ? sheet.lastTarget : NOWHERE;
	soldier.vitals().healableInjury() = sheet.healable;
	auto& stats = soldier.statistics();
	stats.experienceLevel() = sheet.stats[CoopMercSheet::Level];
	stats.strength() = sheet.stats[CoopMercSheet::Strength];
	stats.dexterity() = sheet.stats[CoopMercSheet::Dexterity];
	stats.agility() = sheet.stats[CoopMercSheet::Agility];
	stats.wisdom() = sheet.stats[CoopMercSheet::Wisdom];
	stats.leadership() = sheet.stats[CoopMercSheet::Leadership];
	stats.marksmanship() = sheet.stats[CoopMercSheet::Marksmanship];
	stats.explosives() = sheet.stats[CoopMercSheet::Explosives];
	stats.medical() = sheet.stats[CoopMercSheet::Medical];
	stats.mechanical() = sheet.stats[CoopMercSheet::Mechanical];
	for (std::size_t i = 0; i < sheet.traits.size(); ++i) stats.skillTrait(static_cast<UINT8>(i)) = sheet.traits[i];
	for (std::size_t i = 0; i < changed.size(); ++i)
		soldier.statProgress().changedAt(static_cast<SoldierStatProgressComponent::Stat>(i)) = changed[i];
	soldier.statProgress().increaseMask() = sheet.increased;
	std::copy(sheet.damaged.begin(), sheet.damaged.end(), std::begin(soldier.vitals().criticalStatDamage()));
	auto& condition = soldier.condition();
	condition.extraStrength() = sheet.extra[0];
	condition.extraDexterity() = sheet.extra[1];
	condition.extraAgility() = sheet.extra[2];
	condition.extraWisdom() = sheet.extra[3];
	condition.extraExperienceLevel() = sheet.extraLevel;
	condition.starvationHealthDamage() = sheet.starvedHealth;
	condition.starvationStrengthDamage() = sheet.starvedStrength;
	for (std::size_t i = 0; i < sheet.diseases.size(); ++i)
	{
		condition.diseasePoints(static_cast<UINT8>(i)) = sheet.diseases[i];
		condition.diseaseFlags(static_cast<UINT8>(i)) = sheet.diseaseFlags[i];
	}
	condition.disabilityFlags() = sheet.disabilities;
	for (std::size_t i = 0; i < sheet.drugs.size(); ++i)
	{
		soldier.drugState().duration(static_cast<UINT8>(i)) = sheet.drugs[i];
		soldier.drugState().magnitude(static_cast<UINT8>(i)) = sheet.drugStrength[i];
	}
	soldier.drugState().alcoholLevel() = sheet.alcohol;
	soldier.skillState().cooldown(SOLDIER_COOLDOWN_CRYO) = sheet.frozen;
	auto& camouflage = soldier.camouflage();
	camouflage.jungleApplied() = sheet.paint[0];
	camouflage.urbanApplied() = sheet.paint[1];
	camouflage.desertApplied() = sheet.paint[2];
	camouflage.snowApplied() = sheet.paint[3];
	camouflage.jungleWorn() = sheet.camouflage[0];
	camouflage.urbanWorn() = sheet.camouflage[1];
	camouflage.desertWorn() = sheet.camouflage[2];
	camouflage.snowWorn() = sheet.camouflage[3];
	auto& employment = soldier.employment();
	employment.endTime() = sheet.contractEnd;
	employment.totalLength() = sheet.contractDays;
	employment.insuranceStartDay() = sheet.insuranceStart;
	employment.insuranceLengthDays() = sheet.insuranceDays;
	employment.medicalDeposit() = sheet.deposit;
	soldier.assignment().trainingStat() = static_cast<INT8>(sheet.trainingStat);
	soldier.inventory().keyAccess() = sheet.keyAccess;
	soldier.inventory().zipperFlag() = sheet.zipped ? TRUE : FALSE;
	soldier.inventory().dropPackFlag() = sheet.packLeft ? TRUE : FALSE;
	soldier.keyRing().clear();
	if (!sheet.keys.empty())
	{
		soldier.keyRing().activate();
		for (std::size_t i = 0; i < sheet.keys.size() && i < std::size(soldier.keyRing().slots()); ++i)
			soldier.keyRing().slots()[i] = {sheet.keys[i].first, sheet.keys[i].second};
	}
}
}

CoopClientMercRecords::CoopClientMercRecords() : state_(std::make_unique<State>()) {}
CoopClientMercRecords::~CoopClientMercRecords() { clear(); }

const CoopClientMercRecords::Entry* CoopClientMercRecords::find(TacticalEntityId merc) const noexcept
{
	if (!merc.valid()) return nullptr;
	for (const Entry& entry : state_->entries)
		if (entry.known && entry.sheet.merc == merc) return &entry;
	return nullptr;
}

const CoopMercSheet* CoopClientMercRecords::sheet(TacticalEntityId merc) const noexcept
{
	const Entry* const entry = find(merc);
	return entry ? &entry->sheet : nullptr;
}

const CoopMercItems* CoopClientMercRecords::items(TacticalEntityId merc) const noexcept
{
	const Entry* const entry = find(merc);
	return entry && entry->items.merc == merc ? &entry->items : nullptr;
}

namespace
{
// Every item of a merc who is gone, and the face.
template <class Kept>
void Forget(Kept& entry) noexcept
{
	for (std::size_t slot = 0; slot < entry.inventory.size(); ++slot) ReleaseCoopItem(entry.inventory[slot]);
	if (entry.face >= 0) DeleteFace(entry.face);
	entry = {};
}

template <class Kept>
void TakeOff(Kept& entry) noexcept
{
	if (!entry.dressed) return;
	entry.dressed = false;
	TacticalActor* const soldier = SoldierOf(entry.sheet.merc);
	// Without the soldier its items went with it: nothing of them is known here any more.
	if (!soldier)
	{
		for (CoopItem& item : entry.worn) item = {};
		return;
	}
	std::swap(static_cast<SoldierInventory&>(soldier->inventory()), entry.inventory);
	entry.ui = soldier->uiPresentation();
	entry.flashTimer = soldier->timing().counter(Timer::PortraitFlash);
	entry.panelTimer = soldier->timing().counter(Timer::PanelAnimation);
	soldier->renderBindings().faceIndex() = -1;
}

template <class Kept>
void PutOn(Kept& entry) noexcept
{
	if (!entry.known || entry.dressed) return;
	TacticalActor* const soldier = SoldierOf(entry.sheet.merc);
	if (!soldier) return;
	std::swap(static_cast<SoldierInventory&>(soldier->inventory()), entry.inventory);
	const INT8 level = soldier->uiPresentation().interfaceLevel();
	soldier->uiPresentation() = entry.ui;
	soldier->uiPresentation().interfaceLevel() = level;
	soldier->timing().start(Timer::PortraitFlash, entry.flashTimer);
	soldier->timing().start(Timer::PanelAnimation, entry.panelTimer);
	soldier->renderBindings().faceIndex() = entry.face;
	PutSheet(entry.sheet, entry.changedHere, *soldier);
	entry.dressed = true;
}

// Only what differs is made anew: the other objects keep their place in memory.
template <class Kept>
void MakeItems(Kept& entry)
{
	TacticalActor* const soldier = entry.dressed ? SoldierOf(entry.sheet.merc) : nullptr;
	SoldierInventory& inventory = soldier ? soldier->inventory() : entry.inventory;
	const std::size_t slots = (std::min)(entry.worn.size(), static_cast<std::size_t>(NUM_INV_SLOTS));
	std::array<const CoopItem*, CoopSession::MaximumCoopMercSlots> wanted{};
	for (const CoopItemPocket& pocket : entry.items.slots)
		if (pocket.place < wanted.size()) wanted[pocket.place] = &pocket.item;
	static const CoopItem Nothing{};
	for (std::size_t slot = 0; slot < slots; ++slot)
	{
		const CoopItem& want = wanted[slot] ? *wanted[slot] : Nothing;
		if (SameCoopItem(entry.worn[slot], want)) continue;
		(void)BuildCoopItem(want, inventory[slot], SoldierID{entry.sheet.merc.slot});
		entry.worn[slot] = want;
	}
}

// Stock's SetNewItem, which no header has.
template <class Kept>
void MarkNew(Kept& entry, const std::vector<std::uint8_t>& slots)
{
	TacticalActor* const soldier = entry.dressed ? SoldierOf(entry.sheet.merc) : nullptr;
	SoldierInventory& inventory = soldier ? soldier->inventory() : entry.inventory;
	for (const std::uint8_t slot : slots)
	{
		if (slot >= inventory.size()) continue;
		inventory.newItemCount(slot) = -1;
		inventory.newItemCycleCount(slot) = NEW_ITEM_CYCLE_COUNT;
		inventory.checkForNewItems() = TRUE;
	}
}
}

void CoopClientMercRecords::undress() noexcept
{
	for (Entry& entry : state_->entries) TakeOff(entry);
}

void CoopClientMercRecords::dress() noexcept
{
	try
	{
		for (Entry& entry : state_->entries)
		{
			if (!entry.known || entry.dressed) continue;
			MakeItems(entry);
			PutOn(entry);
		}
	}
	catch (...) {}
}

bool CoopClientMercRecords::take(Page page)
{
	const auto any = [&](CoopBookChapter chapter, unsigned count) {
		for (unsigned number = 0; number < count; ++number)
			if (page(chapter, static_cast<std::uint8_t>(number))) return true;
		return false;
	};
	// A broken line takes the whole book away; the panel keeps what it showed.
	if (!any(CoopBookChapter::MercSheets, CoopSession::MaximumCoopSheetMercs)) return false;
	bool changed = false;
	for (std::size_t place = 0; place < state_->entries.size(); ++place)
	{
		Entry& entry = state_->entries[place];
		const CoopBookPage* const sheetPage = page(CoopBookChapter::MercSheets, static_cast<std::uint8_t>(place));
		CoopMercSheet sheet;
		if (sheetPage && (!entry.known || entry.sheetSeen != Seen(sheetPage)))
		{
			// Bytes this client cannot read leave the merc as they were.
			if (!ReadCoopMercSheet(sheetPage->bytes, sheet)) continue;
			if (entry.known && entry.sheet.merc != sheet.merc)
			{
				TakeOff(entry);
				Forget(entry);
			}
			const bool first = !entry.known || entry.sheetSeen.session != sheetPage->sessionEpoch;
			for (std::size_t i = 0; i < sheet.changed.size(); ++i)
				if (entry.changedThere[i] != sheet.changed[i])
				{
					entry.changedThere[i] = sheet.changed[i];
					// The first page tells of old changes; how old, nobody knows.
					entry.changedHere[i] = first || !sheet.changed[i] ? 0 : (std::max)(GetJA2Clock(), static_cast<UINT32>(1));
				}
			entry.known = true;
			entry.sheetSeen = Seen(sheetPage);
			entry.sheet = std::move(sheet);
			PutProfile(entry.sheet);
			if (entry.dressed)
				if (TacticalActor* const soldier = SoldierOf(entry.sheet.merc))
				{
					soldier->status().clear(~static_cast<UINT32>(SOLDIER_MULTITILE_NZ | SOLDIER_MULTITILE_Z |
						SOLDIER_DRIVER | SOLDIER_PASSENGER));
					PutSheet(entry.sheet, entry.changedHere, *soldier);
				}
			changed = true;
		}
		else if (!sheetPage && entry.known)
		{
			TakeOff(entry);
			Forget(entry);
			changed = true;
		}
		if (!entry.known) continue;

		std::array<const CoopBookPage*, CoopSession::CoopItemPagesPerMerc> pages{};
		bool differs = false;
		for (unsigned part = 0; part < pages.size(); ++part)
		{
			pages[part] = page(CoopBookChapter::MercItems,
				static_cast<std::uint8_t>(place * CoopSession::CoopItemPagesPerMerc + part));
			differs = differs || entry.itemsSeen[part] != Seen(pages[part]);
		}
		// The first page is always there; while it is under way the merc keeps the old things.
		if (!differs || !pages[0]) continue;
		CoopMercItems items;
		bool good = true;
		for (const CoopBookPage* const part : pages) good = good && (!part || ReadCoopMercItems(part->bytes, items));
		if (!good || items.merc != entry.sheet.merc) continue;
		// The pages of a merc come one after the other: what the first moments bring was there
		// all along, and stock lets only new things glow.
		std::vector<std::uint8_t> fresh;
		if (entry.itemsSeen[0].session != pages[0]->sessionEpoch) entry.itemsSince = GetJA2Clock();
		else if (GetJA2Clock() - entry.itemsSince > 5000) fresh = CoopSession::NewCoopMercSlots(entry.items, items);
		for (unsigned part = 0; part < pages.size(); ++part) entry.itemsSeen[part] = Seen(pages[part]);
		entry.items = std::move(items);
		MakeItems(entry);
		MarkNew(entry, fresh);
		changed = true;
	}
	dress();
	return changed;
}

std::int32_t CoopClientMercRecords::face(TacticalEntityId merc) noexcept
{
	Entry* const entry = const_cast<Entry*>(find(merc));
	TacticalActor* const soldier = entry && entry->dressed ? SoldierOf(merc) : nullptr;
	if (!soldier) return -1;
	if (entry->face < 0 && !entry->faceless)
	{
		entry->face = InitSoldierFace(soldier);
		soldier->renderBindings().faceIndex() = entry->face;
		entry->faceless = entry->face < 0;
	}
	return entry->face;
}

void CoopClientMercRecords::clear() noexcept
{
	for (Entry& entry : state_->entries)
	{
		TakeOff(entry);
		Forget(entry);
	}
}

CoopClientMercRecords& GetCoopClientMercRecords()
{
	// Never destroyed: at exit the lists its items are in may be gone before it.
	static CoopClientMercRecords* const records = new CoopClientMercRecords;
	return *records;
}

namespace
{
// The changes of the two chapters when they were taken in last.
std::uint64_t SheetsTaken = 0, ItemsTaken = 0;
}

bool SynchronizeCoopClientMercRecords() noexcept
{
	try
	{
		const std::uint64_t newSheets = CoopClientBookChanges(CoopBookChapter::MercSheets);
		const std::uint64_t newItems = CoopClientBookChanges(CoopBookChapter::MercItems);
		if (SheetsTaken == newSheets && ItemsTaken == newItems) return false;
		SheetsTaken = newSheets;
		ItemsTaken = newItems;
		return GetCoopClientMercRecords().take(&CoopClientBookPage);
	}
	catch (...) { return false; }
}

void ForgetCoopClientMercRecords() noexcept
{
	SheetsTaken = ItemsTaken = 0;
	try { GetCoopClientMercRecords().clear(); }
	catch (...) {}
}

const CoopMercSheet* CoopClientMercSheet(TacticalEntityId merc) noexcept { return GetCoopClientMercRecords().sheet(merc); }
const CoopMercItems* CoopClientMercItems(TacticalEntityId merc) noexcept { return GetCoopClientMercRecords().items(merc); }

bool ApplyCoopCampaignRules(const CoopSession::CoopCampaignRules& rules) noexcept
{
	if (!ValidCoopCampaignRules(rules)) return false;
	GAME_OPTIONS& game = gGameOptions;
	GAME_EXTERNAL_OPTIONS& options = gGameExternalOptions;
	bool changed = false;
	const auto put = [&](auto& to, auto value) {
		const auto wanted = static_cast<std::remove_reference_t<decltype(to)>>(value);
		if (to == wanted) return;
		to = wanted;
		changed = true;
	};
	put(game.fGunNut, rules.gunNut);
	put(game.fAirStrikes, rules.airStrikes);
	put(game.ubGameStyle, rules.style);
	put(game.ubDifficultyLevel, rules.difficulty);
	put(game.fTurnTimeLimit, rules.turnTimeLimit);
	put(game.fIronManMode, rules.ironMan);
	put(game.ubIronManMode, rules.ironManMode);
	put(game.ubBobbyRayQuality, rules.bobbyQuality);
	put(game.ubBobbyRayQuantity, rules.bobbyQuantity);
	put(game.ubProgressSpeedOfItemsChoices, rules.itemProgress);
	put(game.ubInventorySystem, rules.newInventory ? INVENTORY_NEW : INVENTORY_OLD);
	put(game.ubAttachmentSystem, rules.newAttachments ? ATTACHMENT_NEW : ATTACHMENT_OLD);
	put(game.ubSquadSize, rules.squadSize);
	put(game.fNewTraitSystem, rules.newTraits);
	put(options.fFoodSystem, rules.food);
	put(options.fDisease, rules.disease);
	put(options.fDiseaseContaminatesItems, rules.diseaseOnItems);
	put(options.fWeaponOverheating, rules.overheating);
	put(options.fScopeModes, rules.scopeModes);
	put(options.fWeaponResting, rules.weaponResting);
	put(options.fAdvRepairSystem, rules.advancedRepair);
	put(options.fCamoRemoving, rules.camouflageRemoval);
	put(options.fShowCamouflageFaces, rules.camouflageFaces);
	put(options.fBackGround, rules.backgrounds);
	put(options.fDynamicOpinions, rules.opinions);
	put(options.fInventoryCostsAP, rules.inventoryCosts);
	put(options.fUseNCTH, rules.newChanceToHit);
	put(options.fImprovedInterruptSystem, rules.newInterrupts);
	put(options.fCanClimbOnWalls, rules.climbWalls);
	put(options.fAmmoDynamicWeight, rules.ammoWeight);
	put(options.fVehicleInventory, rules.vehicleInventory);
	put(options.gfShowBackpackOwner, rules.backpackOwner);
	put(options.fDelayedGrenadeExplosion, rules.delayedGrenades);
	put(options.ubExternalFeeding, rules.externalFeeding);
	put(options.ubAllowAlternativeWeaponHolding, rules.alternativeHolding);
	put(options.uWeightDivisor, rules.weightDivisor);
	put(options.iStrengthToLiftHalfKilo, rules.strengthToLift);
	put(options.iGunDamageModifier, rules.gunDamage);
	put(options.iMeleeDamageModifier, rules.meleeDamage);
	put(options.iExplosivesDamageModifier, rules.explosivesDamage);
	put(options.iGunRangeModifier, rules.gunRange);
	put(options.usLevelSubpointsToImprove, rules.practice[0]);
	put(options.usHealthSubpointsToImprove, rules.practice[1]);
	put(options.usStrengthSubpointsToImprove, rules.practice[2]);
	put(options.usDexteritySubpointsToImprove, rules.practice[3]);
	put(options.usAgilitySubpointsToImprove, rules.practice[4]);
	put(options.usWisdomSubpointsToImprove, rules.practice[5]);
	put(options.usLeadershipSubpointsToImprove, rules.practice[6]);
	put(options.usMarksmanshipSubpointsToImprove, rules.practice[7]);
	put(options.usExplosivesSubpointsToImprove, rules.practice[8]);
	put(options.usMedicalSubpointsToImprove, rules.practice[9]);
	put(options.usMechanicalSubpointsToImprove, rules.practice[10]);
	return changed;
}
