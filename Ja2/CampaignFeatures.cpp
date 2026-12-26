#include "CampaignFeatures.h"

#include "GameSettings.h"

namespace
{
constexpr std::uint64_t Bit(CampaignFeature feature) noexcept { return CampaignFeatureBit(feature); }

// The features that are one switch in the options.
struct FeatureSwitch
{
	CampaignFeature feature;
	BOOLEAN GAME_EXTERNAL_OPTIONS::* option;
};

const FeatureSwitch Switches[] = {
	{CampaignFeature::NewChanceToHit, &GAME_EXTERNAL_OPTIONS::fUseNCTH},
	{CampaignFeature::DrassenCounterattack, &GAME_EXTERNAL_OPTIONS::ubSendTroopsToDrassen},
	{CampaignFeature::Intel, &GAME_EXTERNAL_OPTIONS::fIntelResource},
	{CampaignFeature::Prisoners, &GAME_EXTERNAL_OPTIONS::fAllowPrisonerSystem},
	{CampaignFeature::MineWorkers, &GAME_EXTERNAL_OPTIONS::fMineRequiresWorkers},
	{CampaignFeature::EnemyAmbushes, &GAME_EXTERNAL_OPTIONS::fEnableChanceOfEnemyAmbushes},
	{CampaignFeature::EnemyAssassins, &GAME_EXTERNAL_OPTIONS::fEnemyAssassins},
	{CampaignFeature::EnemyRoles, &GAME_EXTERNAL_OPTIONS::fEnemyRoles},
	{CampaignFeature::EnemyMedics, &GAME_EXTERNAL_OPTIONS::fEnemyMedics},
	{CampaignFeature::EnemyOfficers, &GAME_EXTERNAL_OPTIONS::fEnemyOfficers},
	{CampaignFeature::EnemyGenerals, &GAME_EXTERNAL_OPTIONS::fEnemyGenerals},
	{CampaignFeature::Kerberus, &GAME_EXTERNAL_OPTIONS::fPMC},
	{CampaignFeature::Food, &GAME_EXTERNAL_OPTIONS::fFoodSystem},
	{CampaignFeature::Disease, &GAME_EXTERNAL_OPTIONS::fDisease},
	{CampaignFeature::DynamicOpinions, &GAME_EXTERNAL_OPTIONS::fDynamicOpinions},
	{CampaignFeature::DynamicDialogue, &GAME_EXTERNAL_OPTIONS::fDynamicDialogue},
	{CampaignFeature::StrategicDivision, &GAME_EXTERNAL_OPTIONS::fASDActive},
	{CampaignFeature::EnemyHelicopters, &GAME_EXTERNAL_OPTIONS::fEnemyHeliActive},
	{CampaignFeature::EnemyVehiclesMove, &GAME_EXTERNAL_OPTIONS::fEnemyTanksCanMoveInTactical},
	{CampaignFeature::BloodcatRaids, &GAME_EXTERNAL_OPTIONS::gRaid_Bloodcats},
	{CampaignFeature::BanditRaids, &GAME_EXTERNAL_OPTIONS::gRaid_Bandits},
	{CampaignFeature::ZombieRaids, &GAME_EXTERNAL_OPTIONS::gRaid_Zombies},
	{CampaignFeature::MilitiaVolunteers, &GAME_EXTERNAL_OPTIONS::fMilitiaVolunteerPool},
	{CampaignFeature::MilitiaTacticalCommand, &GAME_EXTERNAL_OPTIONS::fAllowTacticalMilitiaCommand},
	{CampaignFeature::MilitiaStrategicCommand, &GAME_EXTERNAL_OPTIONS::fMilitiaStrategicCommand},
	{CampaignFeature::MilitiaSectorEquipment, &GAME_EXTERNAL_OPTIONS::fMilitiaUseSectorInventory},
	{CampaignFeature::MilitiaResources, &GAME_EXTERNAL_OPTIONS::fMilitiaResources},
	{CampaignFeature::CloseCombat, &GAME_EXTERNAL_OPTIONS::fEnhancedCloseCombatSystem},
	{CampaignFeature::ImprovedInterrupts, &GAME_EXTERNAL_OPTIONS::fImprovedInterruptSystem},
	{CampaignFeature::Overheating, &GAME_EXTERNAL_OPTIONS::fWeaponOverheating},
	{CampaignFeature::Rain, &GAME_EXTERNAL_OPTIONS::gfAllowRain},
	{CampaignFeature::Lightning, &GAME_EXTERNAL_OPTIONS::gfAllowLightning},
	{CampaignFeature::Sandstorms, &GAME_EXTERNAL_OPTIONS::gfAllowSandStorms},
	{CampaignFeature::Snow, &GAME_EXTERNAL_OPTIONS::gfAllowSnow},
	{CampaignFeature::RebelCommand, &GAME_EXTERNAL_OPTIONS::fRebelCommandEnabled},
	{CampaignFeature::TransportGroups, &GAME_EXTERNAL_OPTIONS::fStrategicTransportGroupsEnabled}
};

const int Flags[CampaignFeatureCount] = {
	FF_NCTH,
	FF_DROP_ALL,
	FF_DROP_ALL_DAMAGED,
	FF_SUPPRESSION,
	FF_TRIGGER_MASSIVE_ENEMY_COUNTERATTACK_AT_DRASSEN,
	FF_AGGRESSIVE_STRATEGIC_AI,
	FF_AGGRESSIVE_STRATEGIC_AI_2,
	FF_INTEL,
	FF_PRISONERS,
	FF_MINES_REQUIRE_WORKERS,
	FF_ENEMY_AMBUSHES,
	FF_ENEMY_ASSASSINS,
	FF_ENEMY_ROLES,
	FF_ENEMY_ROLE_MEDIC,
	FF_ENEMY_ROLE_OFFICER,
	FF_ENEMY_ROLE_GENERAL,
	FF_KERBERUS,
	FF_FOOD,
	FF_DISEASE,
	FF_DYNAMIC_OPINIONS,
	FF_DYNAMIC_DIALOGUE,
	FF_ASD,
	FF_ASD_HELICOPTERS,
	FF_ENEMY_VEHICLES_CAN_MOVE,
	FF_ZOMBIES,
	FF_BLOODCAT_RAIDS,
	FF_BANDIT_RAIDS,
	FF_ZOMBIE_RAIDS,
	FF_MILITIA_VOLUNTEER_POOL,
	FF_ALLOW_TACTICAL_MILITIA_COMMAND,
	FF_ALLOW_STRATEGIC_MILITIA_COMMAND,
	FF_MILITIA_USE_SECTOR_EQUIPMENT,
	FF_MILITIA_REQUIRE_RESOURCES,
	FF_ENHANCED_CLOSE_COMBAT_SYSTEM,
	FF_IMPROVED_INTERRUPT_SYSTEM,
	FF_OVERHEATING,
	FF_ALLOW_RAIN,
	FF_ALLOW_LIGHTNING,
	FF_ALLOW_SANDSTORM,
	FF_ALLOW_SNOW,
	FF_REBEL_COMMAND,
	FF_STRATEGIC_TRANSPORT_GROUPS
};

// The player's own zombies switch, from the moment a campaign takes it over.
bool ZombiesTaken = false;
BOOLEAN PlayersZombies = FALSE;
}

int CampaignFeatureFlag(CampaignFeature feature) noexcept
{
	return feature < CampaignFeature::Count ? Flags[static_cast<std::size_t>(feature)] : FF_FEATURES_SCREEN;
}

std::uint64_t ReadCampaignFeatures() noexcept
{
	std::uint64_t on = 0;
	for (const auto& entry : Switches)
		if (gGameExternalOptions.*entry.option) on |= Bit(entry.feature);
	if (gGameExternalOptions.fEnemiesDropAllItems == 1) on |= Bit(CampaignFeature::DropAll);
	if (gGameExternalOptions.fEnemiesDropAllItems == 2) on |= Bit(CampaignFeature::DropAllDamaged);
	if (gGameExternalOptions.sSuppressionEffectiveness != 0) on |= Bit(CampaignFeature::Suppression);
	if (gGameExternalOptions.ubAgressiveStrategicAI == 1) on |= Bit(CampaignFeature::AggressiveAi);
	if (gGameExternalOptions.ubAgressiveStrategicAI == 2) on |= Bit(CampaignFeature::AggressiveAi2);
	if (gGameSettings.fOptions[TOPTION_ZOMBIES]) on |= Bit(CampaignFeature::Zombies);
	return on;
}

void ApplyCampaignFeatures(std::uint64_t on, std::uint64_t which) noexcept
{
	const std::uint64_t before = ReadCampaignFeatures();
	const std::uint64_t wanted = (before & ~which) | (on & which);
	const std::uint64_t changed = before ^ wanted;
	const auto wants = [wanted](CampaignFeature feature) { return (wanted & Bit(feature)) != 0; };
	for (const auto& entry : Switches)
		if (changed & Bit(entry.feature)) gGameExternalOptions.*entry.option = wants(entry.feature) ? TRUE : FALSE;
	// Stock's features screen brings the people along that intel needs.
	if ((changed & Bit(CampaignFeature::Intel)) && wants(CampaignFeature::Intel))
		gGameExternalOptions.bExtraCivilians = gGameExternalOptions.bExtraMerchants = TRUE;
	if (changed & (Bit(CampaignFeature::DropAll) | Bit(CampaignFeature::DropAllDamaged)))
		gGameExternalOptions.fEnemiesDropAllItems = wants(CampaignFeature::DropAll) ? 1 : wants(CampaignFeature::DropAllDamaged) ? 2 : 0;
	if (changed & Bit(CampaignFeature::Suppression))
		gGameExternalOptions.sSuppressionEffectiveness = wants(CampaignFeature::Suppression) ? 100 : 0;
	if (changed & (Bit(CampaignFeature::AggressiveAi) | Bit(CampaignFeature::AggressiveAi2)))
		gGameExternalOptions.ubAgressiveStrategicAI = wants(CampaignFeature::AggressiveAi) ? 1 : wants(CampaignFeature::AggressiveAi2) ? 2 : 0;
	if (changed & Bit(CampaignFeature::Zombies))
	{
		if (!ZombiesTaken) PlayersZombies = gGameSettings.fOptions[TOPTION_ZOMBIES];
		ZombiesTaken = true;
		gGameSettings.fOptions[TOPTION_ZOMBIES] = wants(CampaignFeature::Zombies) ? TRUE : FALSE;
	}
}

void ReturnPlayersOwnFeatures() noexcept
{
	if (ZombiesTaken) gGameSettings.fOptions[TOPTION_ZOMBIES] = PlayersZombies;
	ZombiesTaken = false;
}

void KeepCampaignFeatures() noexcept
{
	static_assert(sizeof(gGameOptions.ubCampaignFeatures) * 8 >= CampaignFeatureCount, "every feature has its bit");
	const std::uint64_t on = ReadCampaignFeatures();
	gGameOptions.ubCampaignFeatureCount = static_cast<UINT8>(CampaignFeatureCount);
	for (unsigned byte = 0; byte < sizeof(gGameOptions.ubCampaignFeatures); ++byte)
		gGameOptions.ubCampaignFeatures[byte] = static_cast<UINT8>(on >> (8u * byte));
}

bool RestoreCampaignFeatures() noexcept
{
	const unsigned kept = gGameOptions.ubCampaignFeatureCount;
	if (!kept) return false;
	std::uint64_t on = 0;
	for (unsigned byte = 0; byte < sizeof(gGameOptions.ubCampaignFeatures); ++byte)
		on |= static_cast<std::uint64_t>(gGameOptions.ubCampaignFeatures[byte]) << (8u * byte);
	// A feature the save does not know yet, because its version was older, stays as the files say.
	const std::uint64_t known = kept >= CampaignFeatureCount ? AllCampaignFeatures : (std::uint64_t{1} << kept) - 1;
	ApplyCampaignFeatures(on, known);
	return true;
}
