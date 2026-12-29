#include "DedicatedCoopMercRecords.h"

#include "Animation Control.h"
#include "CoopItemRecords.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "Overhead.h"
#include "Points.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorMobility.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Vehicles.h"
#include "Weapons.h"
#include "World Items.h"

#include <Multiplayer/CoopTurnProgress.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <limits>
#include <utility>

// Stock's count of the ones on the list of the team that moves (Interface.cpp).
extern UINT16 gubProgNumEnemies;
extern UINT16 gubProgCurEnemy;

using CoopSession::CoopBookChapter;
using CoopSession::CoopMercItems;
using CoopSession::CoopMercSheet;

namespace
{
using Stat = SoldierStatProgressComponent::Stat;
static_assert(static_cast<int>(Stat::Level) == CoopMercSheet::Level && static_cast<int>(Stat::Health) == CoopMercSheet::Health &&
	static_cast<int>(Stat::Strength) == CoopMercSheet::Strength && static_cast<int>(Stat::Dexterity) == CoopMercSheet::Dexterity &&
	static_cast<int>(Stat::Agility) == CoopMercSheet::Agility && static_cast<int>(Stat::Wisdom) == CoopMercSheet::Wisdom &&
	static_cast<int>(Stat::Leadership) == CoopMercSheet::Leadership &&
	static_cast<int>(Stat::Marksmanship) == CoopMercSheet::Marksmanship &&
	static_cast<int>(Stat::Explosives) == CoopMercSheet::Explosives && static_cast<int>(Stat::Medical) == CoopMercSheet::Medical &&
	static_cast<int>(Stat::Mechanical) == CoopMercSheet::Mechanical &&
	SoldierStatProgressComponent::StatCount == CoopSession::CoopMercStats, "the sheet keeps stock's order of the stats");
static_assert(SoldierStatisticsComponent::SkillTraitCapacity == CoopSession::CoopMercTraits &&
	NUM_DAMAGABLE_STATS == CoopSession::CoopMercDamagedStats && DRUG_EFFECT_MAX == CoopSession::CoopMercDrugs &&
	NUM_DISEASES == CoopSession::CoopMercDiseases && NUM_INV_SLOTS <= CoopSession::MaximumCoopMercSlots &&
	SOLDIER_NAME_LENGTH <= CoopSession::CoopMercNameUnits, "a sheet has room for all of a merc");

// The states with a sign on the face or in the panel; the others are the server's own.
constexpr UINT32 ShownStatus = SOLDIER_DEAD | SOLDIER_ROBOT | SOLDIER_VEHICLE | SOLDIER_MUTE | SOLDIER_GASSED |
	SOLDIER_DRIVER | SOLDIER_PASSENGER | SOLDIER_PC;
constexpr UINT32 ShownFeatures = SOLDIER_COVERT_CIV | SOLDIER_COVERT_SOLDIER | SOLDIER_RADIO_OPERATOR_SCANNING |
	SOLDIER_RADIO_OPERATOR_LISTENING | SOLDIER_RADIO_OPERATOR_JAMMING;
constexpr UINT32 ShownMoreFeatures = SOLDIER_TRAIT_FOCUS;

template <class To, class From>
To Fit(From value) noexcept
{
	return static_cast<To>((std::clamp)(static_cast<std::int64_t>(value),
		static_cast<std::int64_t>((std::numeric_limits<To>::min)()), static_cast<std::int64_t>((std::numeric_limits<To>::max)())));
}

// UpdateSMPanel's checks for the climb button.
bool MayClimb(TacticalActor& merc)
{
	if (!TacticalActorMobility::isValidStance(merc, ANIM_CROUCH)) return false;
	const auto affordable = [&](INT16 points, INT16 breath) { return EnoughPoints(&merc, points, breath, FALSE) != FALSE; };
	BOOLEAN lower = FALSE, higher = FALSE;
	GetMercClimbDirection(merc.identity().id(), &lower, &higher);
	if ((lower || higher) && affordable(GetAPsToClimbRoof(&merc, lower), GetBPsToClimbRoof(&merc, lower))) return true;
	INT8 direction = 0;
	const auto grid = merc.position().gridNo();
	const INT8 facing = static_cast<INT8>(merc.position().direction());
	if (gGameExternalOptions.fCanClimbOnWalls && FindWallJumpDirection(&merc, grid, facing, &direction) &&
		affordable(GetAPsToJumpWall(&merc, FALSE), GetBPsToJumpWall(&merc, FALSE))) return true;
	return FindFenceJumpDirection(&merc, grid, facing, &direction) &&
		affordable(GetAPsToJumpFence(&merc, FALSE), GetBPsToJumpFence(&merc, FALSE));
}

// What stock's CheckForMercContMove asks of the merc; whether there is a way and points for
// it the client asks when the mouse is on the face.
std::int32_t WayOn(const TacticalActor& merc) noexcept
{
	if (!IsJa2TacticalCombatActive() || merc.vitals().health() < OKLIFE ||
		(merc.collapseState().tactical() && merc.vitals().breath() < OKBREATH)) return -1;
	const UINT16 animation = merc.animationPlayback().state();
	if (animation < NUMANIMATIONSTATES && (gAnimControl[animation].uiFlags & ANIM_MOVING)) return -1;
	const INT32 grid = merc.movement().continuedPathValid() ? merc.movement().continuedPathGrid() : merc.pathing().finalDestinationGrid();
	return TileIsOutOfBounds(grid) || grid == merc.position().gridNo() ? -1 : grid;
}

std::uint8_t MayDo(TacticalActor& merc)
{
	if (merc.vitals().health() < OKLIFE || (merc.status().flags() & SOLDIER_VEHICLE) || TileIsOutOfBounds(merc.position().gridNo()))
		return 0;
	std::uint8_t can = 0;
	const UINT16 animation = merc.animationPlayback().state();
	UINT8 height = merc.animationIntent().desiredHeight();
	if (height == NO_DESIRED_HEIGHT && animation < NUMANIMATIONSTATES) height = gAnimControl[animation].ubEndHeight;
	if ((height == ANIM_STAND && TacticalActorMobility::isValidStance(merc, ANIM_CROUCH)) ||
		(height == ANIM_CROUCH && TacticalActorMobility::isValidStance(merc, ANIM_PRONE))) can |= CoopMercSheet::LowerStance;
	if (MayClimb(merc)) can |= CoopMercSheet::Climb;
	return can;
}

// Stock's drop-pack button takes a pack back while one with the merc's name lies in the sector.
bool PackLeft(const TacticalActor& merc) noexcept
{
	if (merc.inventory().size() > BPACKPOCKPOS && merc.inventory()[BPACKPOCKPOS].exists()) return false;
	for (UINT32 i = 0; i < guiNumWorldItems; ++i)
		if (gWorldItems[i].soldierID == merc.identity().id() && gWorldItems[i].object.exists()) return true;
	return false;
}

// Calls `use(merc, place in the team, full, here)` for every merc whose pages are due, and
// `gone(place)` for the places nobody is in.
template <class Use, class Gone>
void ForTeam(const CoopSession::CoopBookView& view, Use&& use, Gone&& gone)
{
	auto& repository = GetJa2SoldierRepository();
	const std::size_t first = gTacticalStatus.Team[OUR_TEAM].bFirstID.i;
	const std::size_t last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	for (std::size_t place = 0; place < CoopSession::MaximumCoopSheetMercs; ++place)
	{
		TacticalActor* const merc = first + place <= last && first + place < repository.capacity()
			? repository.resolve(first + place) : nullptr;
		if (!merc || !merc->roster().active() || merc->roster().team() != OUR_TEAM || !GetJa2TacticalEntityId(*merc).valid())
		{
			gone(static_cast<std::uint8_t>(place));
			continue;
		}
		const TacticalEntityId id = GetJa2TacticalEntityId(*merc);
		// Who stands in the loaded sector is the one's who leads them there. The others are
		// written too: the map shows everybody, and it opens over a sector as well.
		const bool here = view.tactical && merc->roster().inSector();
		use(*merc, static_cast<std::uint8_t>(place), here ? view.controls(id) : !view.ownedByOther(id), here);
	}
}
}

CoopSession::CoopCampaignRules CaptureCoopCampaignRules() noexcept
{
	CoopSession::CoopCampaignRules rules;
	const GAME_OPTIONS& game = gGameOptions;
	const GAME_EXTERNAL_OPTIONS& options = gGameExternalOptions;
	const auto yes = [](auto value) { return static_cast<std::uint8_t>(value ? 1 : 0); };
	rules.gunNut = yes(game.fGunNut);
	rules.airStrikes = yes(game.fAirStrikes);
	rules.style = game.ubGameStyle;
	rules.difficulty = game.ubDifficultyLevel;
	rules.turnTimeLimit = yes(game.fTurnTimeLimit);
	rules.ironMan = yes(game.fIronManMode);
	rules.ironManMode = game.ubIronManMode;
	rules.bobbyQuality = game.ubBobbyRayQuality;
	rules.bobbyQuantity = game.ubBobbyRayQuantity;
	rules.itemProgress = game.ubProgressSpeedOfItemsChoices;
	rules.newInventory = yes(game.ubInventorySystem == INVENTORY_NEW);
	rules.newAttachments = yes(game.ubAttachmentSystem == ATTACHMENT_NEW);
	rules.squadSize = game.ubSquadSize;
	rules.newTraits = yes(game.fNewTraitSystem);
	rules.food = yes(options.fFoodSystem);
	rules.disease = yes(options.fDisease);
	rules.diseaseOnItems = yes(options.fDiseaseContaminatesItems);
	rules.overheating = yes(options.fWeaponOverheating);
	rules.scopeModes = yes(options.fScopeModes);
	rules.weaponResting = yes(options.fWeaponResting);
	rules.advancedRepair = yes(options.fAdvRepairSystem);
	rules.camouflageRemoval = yes(options.fCamoRemoving);
	rules.camouflageFaces = yes(options.fShowCamouflageFaces);
	rules.backgrounds = yes(options.fBackGround);
	rules.opinions = yes(options.fDynamicOpinions);
	rules.inventoryCosts = yes(options.fInventoryCostsAP);
	rules.newChanceToHit = yes(options.fUseNCTH);
	rules.newInterrupts = yes(options.fImprovedInterruptSystem);
	rules.climbWalls = yes(options.fCanClimbOnWalls);
	rules.ammoWeight = yes(options.fAmmoDynamicWeight);
	rules.vehicleInventory = yes(options.fVehicleInventory);
	rules.backpackOwner = yes(options.gfShowBackpackOwner);
	rules.delayedGrenades = yes(options.fDelayedGrenadeExplosion);
	rules.externalFeeding = options.ubExternalFeeding;
	rules.alternativeHolding = options.ubAllowAlternativeWeaponHolding;
	// A client divides by these.
	rules.weightDivisor = options.uWeightDivisor > 0.0f ? options.uWeightDivisor : 1.0f;
	rules.strengthToLift = options.iStrengthToLiftHalfKilo > 0.0f ? options.iStrengthToLiftHalfKilo : 1.0f;
	rules.gunDamage = options.iGunDamageModifier;
	rules.meleeDamage = options.iMeleeDamageModifier;
	rules.explosivesDamage = options.iExplosivesDamageModifier;
	rules.gunRange = options.iGunRangeModifier;
	rules.practice = {options.usLevelSubpointsToImprove, options.usHealthSubpointsToImprove, options.usStrengthSubpointsToImprove,
		options.usDexteritySubpointsToImprove, options.usAgilitySubpointsToImprove, options.usWisdomSubpointsToImprove,
		options.usLeadershipSubpointsToImprove, options.usMarksmanshipSubpointsToImprove, options.usExplosivesSubpointsToImprove,
		options.usMedicalSubpointsToImprove, options.usMechanicalSubpointsToImprove};
	return rules;
}

CoopMercSheet CaptureCoopMercSheet(TacticalActor& merc, bool full, bool here)
{
	CoopMercSheet sheet;
	sheet.merc = GetJa2TacticalEntityId(merc);
	sheet.full = full;
	sheet.profile = merc.identity().profile();
	const auto& name = merc.identity().name();
	for (std::size_t i = 0; i < std::size(name) && name[i]; ++i) sheet.name.push_back(static_cast<wchar_t>(name[i]));
	sheet.status = merc.status().flags() & ShownStatus;
	const MERCPROFILESTRUCT* const profile = merc.identity().profile() < NUM_PROFILES
		? &gMercProfiles[merc.identity().profile()] : nullptr;
	if (profile)
	{
		for (std::size_t i = 0; i < NAME_LENGTH && profile->zName[i]; ++i)
			sheet.fullName.push_back(static_cast<wchar_t>(profile->zName[i]));
		sheet.made = profile->Type == PROFILETYPE_IMP;
		sheet.face = profile->ubFaceIndex;
		sheet.facePlaces = {profile->usEyesX, profile->usEyesY, profile->usMouthX, profile->usMouthY};
	}
	const auto& vitals = merc.vitals();
	sheet.life = (std::max<INT8>)(vitals.health(), 0);
	sheet.lifeMax = (std::max<INT8>)(vitals.maximumHealth(), 0);
	sheet.breath = (std::max<INT8>)(vitals.breath(), 0);
	sheet.breathMax = (std::max<INT8>)(vitals.maximumBreath(), 0);
	sheet.bleeding = vitals.bleeding();
	sheet.morale = merc.morale().morale();
	sheet.assignment = merc.assignment().current();
	sheet.previousAssignment = merc.assignment().previous();
	const UINT32 status = merc.status().flags();
	sheet.vehicle = (status & SOLDIER_VEHICLE) ? merc.vehicleState().tacticalVehicleId() : merc.deployment().vehicleId();
	if ((status & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) && sheet.vehicle >= 0 && sheet.vehicle < ubNumberOfVehicles)
	{
		sheet.seat = GetSeatIndexFromSoldier(&merc);
		sheet.vehicleType = pVehicleList[sheet.vehicle].ubVehicleType;
	}
	sheet.asleep = merc.assignment().isAsleep();
	sheet.aidProviders = merc.service().providerCount();
	if (merc.service().hasPartner()) sheet.aidPartner = merc.service().partner().i;
	sheet.hit = merc.animationActivity().hitPhase();
	sheet.moving = here && merc.pathing().finalDestinationGrid() != merc.position().gridNo();
	sheet.blinded = merc.perception().isBlinded();
	sheet.spotting = merc.skillState().hasCounter(SOLDIER_COUNTER_SPOTTER);
	sheet.features = merc.featureFlags().primaryFlags() & ShownFeatures;
	sheet.moreFeatures = merc.featureFlags().secondaryFlags() & ShownMoreFeatures;
	sheet.enemiesSeen = merc.awareness().opponentCount();
	sheet.stealth = merc.movement().stealthMode() ? 1 : 0;
	sheet.weaponMode = (std::max<INT8>)(merc.attackSelection().weaponMode(), 0);
	sheet.scopeMode = merc.attackSelection().scopeMode();
	sheet.mercenaryType = merc.employment().mercenaryType();
	sheet.food = merc.condition().foodLevel();
	sheet.drink = merc.condition().drinkLevel();
	if (!full) return sheet;

	if (here)
	{
		sheet.can = MayDo(merc);
		sheet.wayOn = WayOn(merc);
	}
	sheet.healable = vitals.healableInjury();
	const auto& stats = merc.statistics();
	sheet.stats = {stats.experienceLevel(), vitals.maximumHealth(), stats.strength(), stats.dexterity(), stats.agility(), stats.wisdom(),
		stats.leadership(), stats.marksmanship(), stats.explosives(), stats.medical(), stats.mechanical()};
	for (std::size_t i = 0; i < sheet.changed.size(); ++i) sheet.changed[i] = merc.statProgress().changedAt(static_cast<Stat>(i));
	sheet.increased = merc.statProgress().increaseMask();
	for (std::size_t i = 0; i < sheet.traits.size(); ++i) sheet.traits[i] = stats.skillTrait(static_cast<UINT8>(i));
	std::copy(std::begin(vitals.criticalStatDamage()), std::end(vitals.criticalStatDamage()), sheet.damaged.begin());
	const auto& condition = merc.condition();
	sheet.extra = {condition.extraStrength(), condition.extraDexterity(), condition.extraAgility(), condition.extraWisdom()};
	sheet.extraLevel = condition.extraExperienceLevel();
	sheet.starvedHealth = condition.starvationHealthDamage();
	sheet.starvedStrength = condition.starvationStrengthDamage();
	for (std::size_t i = 0; i < sheet.diseases.size(); ++i)
	{
		sheet.diseases[i] = condition.diseasePoints(static_cast<UINT8>(i));
		sheet.diseaseFlags[i] = condition.diseaseFlags(static_cast<UINT8>(i));
	}
	sheet.disabilities = condition.disabilityFlags();
	for (std::size_t i = 0; i < sheet.drugs.size(); ++i)
	{
		sheet.drugs[i] = merc.drugState().duration(static_cast<UINT8>(i));
		sheet.drugStrength[i] = merc.drugState().magnitude(static_cast<UINT8>(i));
	}
	sheet.alcohol = merc.drugState().alcoholLevel();
	sheet.frozen = merc.skillState().cooldown(SOLDIER_COOLDOWN_CRYO);
	const auto& camouflage = merc.camouflage();
	sheet.paint = {camouflage.jungleApplied(), camouflage.urbanApplied(), camouflage.desertApplied(), camouflage.snowApplied()};
	sheet.camouflage = {camouflage.jungleWorn(), camouflage.urbanWorn(), camouflage.desertWorn(), camouflage.snowWorn()};
	// Stock shows neither for a vehicle, and works both out by dividing.
	if (!(merc.status().flags() & SOLDIER_VEHICLE) && vitals.maximumHealth() > 0)
	{
		sheet.armour = Fit<std::uint8_t>(ArmourPercent(&merc));
		sheet.weight = Fit<std::uint16_t>(CalculateCarriedWeight(&merc));
	}
	const auto& employment = merc.employment();
	sheet.contractEnd = employment.endTime();
	sheet.contractDays = employment.totalLength();
	sheet.insuranceStart = employment.insuranceStartDay();
	sheet.insuranceDays = employment.insuranceLengthDays();
	sheet.deposit = employment.medicalDeposit();
	sheet.trainingStat = static_cast<std::uint8_t>(merc.assignment().trainingStat());
	sheet.zipped = merc.inventory().zipperFlag() != FALSE;
	sheet.packLeft = here && PackLeft(merc);
	sheet.keyAccess = merc.inventory().keyAccess();
	if (merc.keyRing().active())
		// With the empty places between, so that every key keeps its place on the ring.
		for (std::size_t i = 0; i < std::size(merc.keyRing().slots()) && i < CoopSession::CoopMercKeys; ++i)
			if (const KEY_ON_RING& key = merc.keyRing().slots()[i]; key.ubNumber)
			{
				sheet.keys.resize(i, {std::uint8_t{INVALID_KEY_NUMBER}, std::uint8_t{0}});
				sheet.keys.emplace_back(key.ubKeyID, key.ubNumber);
			}
	sheet.lastTarget = merc.targeting().lastGridNo();
	if (profile)
	{
		sheet.gains = {profile->sExpLevelGain, profile->sLifeGain, profile->sStrengthGain, profile->sDexterityGain,
			profile->sAgilityGain, profile->sWisdomGain, profile->sLeadershipGain, profile->sMarksmanshipGain,
			profile->sExplosivesGain, profile->sMedicalGain, profile->sMechanicGain};
		const auto& records = profile->records;
		sheet.kills = Fit<std::uint16_t>(records.usKillsElites + records.usKillsRegulars + records.usKillsAdmins +
			records.usKillsHostiles + records.usKillsCreatures + records.usKillsZombies + records.usKillsTanks + records.usKillsOthers);
		sheet.assists = Fit<std::uint16_t>(records.usAssistsMercs + records.usAssistsMilitia + records.usAssistsOthers);
		sheet.background = profile->usBackground;
		sheet.sex = static_cast<std::uint8_t>(profile->bSex);
		sheet.disability = profile->bDisability;
		sheet.attitude = profile->bAttitude;
		sheet.character = profile->bCharacterTrait;
	}
	return sheet;
}

CoopMercItems CaptureCoopMercItems(const TacticalActor& merc, bool full)
{
	CoopMercItems items;
	items.merc = GetJa2TacticalEntityId(merc);
	items.full = full;
	const SoldierInventory& inventory = merc.inventory();
	const std::size_t slots = (std::min)(inventory.size(), CoopSession::MaximumCoopMercSlots);
	for (std::size_t slot = 0; slot < slots; ++slot)
	{
		// What everybody sees on a team mate: the face's gear and the hands.
		if (!full && slot != HELMETPOS && slot != HEAD1POS && slot != HEAD2POS && slot != HANDPOS && slot != SECONDHANDPOS) continue;
		if (!inventory[slot].exists()) continue;
		CoopSession::CoopItemPocket pocket;
		pocket.place = static_cast<std::uint8_t>(slot);
		pocket.item = CaptureCoopItem(inventory[slot]);
		if (pocket.item.exists()) items.slots.push_back(std::move(pocket));
	}
	return items;
}

void WriteDedicatedCoopCampaignRules(const CoopSession::CoopBookView&, CoopSession::CoopBookPublisher& book)
{
	const CoopSession::CoopCampaignRules rules = CaptureCoopCampaignRules();
	// No page rather than one no client may play by: they keep what they have.
	if (CoopSession::ValidCoopCampaignRules(rules)) (void)book.write(CoopBookChapter::CampaignRules, 0, WriteCoopCampaignRules(rules));
}

void WriteDedicatedCoopMercSheets(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	if (!view.map()) return;
	ForTeam(view, [&](TacticalActor& merc, std::uint8_t place, bool, bool here) {
		// The map's character panel shows everybody of the team, as in stock.
		(void)book.write(CoopBookChapter::MercSheets, place, WriteCoopMercSheet(CaptureCoopMercSheet(merc, true, here)));
	}, [&](std::uint8_t place) { (void)book.write(CoopBookChapter::MercSheets, place, {}); });
}

void WriteDedicatedCoopMercItems(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	if (!view.map()) return;
	const auto page = [](std::uint8_t place, unsigned part) {
		return static_cast<std::uint8_t>(place * CoopSession::CoopItemPagesPerMerc + part);
	};
	ForTeam(view, [&](TacticalActor& merc, std::uint8_t place, bool full, bool) {
		// And so does its inventory there, over a sector that is won as well; only the owner may
		// take anything out of it.
		const auto pages = WriteCoopMercItems(CaptureCoopMercItems(merc, full || view.strategic || view.securedSector), BIGPOCK1POS);
		for (unsigned part = 0; part < pages.size(); ++part) (void)book.write(CoopBookChapter::MercItems, page(place, part), pages[part]);
	}, [&](std::uint8_t place) {
		for (unsigned part = 0; part < CoopSession::CoopItemPagesPerMerc; ++part)
			(void)book.write(CoopBookChapter::MercItems, page(place, part), {});
	});
}

void WriteDedicatedCoopTurnBar(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	CoopSession::CoopTurnProgress progress;
	if (view.tactical && IsJa2TacticalTurnBasedCombat() && GetJa2TacticalCurrentTeam() != OUR_TEAM)
		progress = {gubProgNumEnemies, (std::min)(gubProgCurEnemy, gubProgNumEnemies)};
	(void)book.write(CoopBookChapter::TurnBar, 0,
		progress.valid() ? WriteCoopTurnProgress(progress) : std::vector<std::uint8_t>{});
}
