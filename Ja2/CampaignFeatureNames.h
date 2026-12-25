#ifndef JA2_CAMPAIGN_FEATURE_NAMES_H
#define JA2_CAMPAIGN_FEATURE_NAMES_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

// The 1.13 features stock's features screen switches (the FF_ flags of
// GameSettings.h), by the names the server's --campaign-features takes. A co-op
// campaign keeps them in its save as bits, one per row of this table: a row may be
// added at the end, but none may ever be moved or taken out.
enum class CampaignFeature : std::uint8_t
{
	NewChanceToHit,
	DropAll,
	DropAllDamaged,
	Suppression,
	DrassenCounterattack,
	AggressiveAi,
	AggressiveAi2,
	Intel,
	Prisoners,
	MineWorkers,
	EnemyAmbushes,
	EnemyAssassins,
	EnemyRoles,
	EnemyMedics,
	EnemyOfficers,
	EnemyGenerals,
	Kerberus,
	Food,
	Disease,
	DynamicOpinions,
	DynamicDialogue,
	StrategicDivision,
	EnemyHelicopters,
	EnemyVehiclesMove,
	Zombies,
	BloodcatRaids,
	BanditRaids,
	ZombieRaids,
	MilitiaVolunteers,
	MilitiaTacticalCommand,
	MilitiaStrategicCommand,
	MilitiaSectorEquipment,
	MilitiaResources,
	CloseCombat,
	ImprovedInterrupts,
	Overheating,
	Rain,
	Lightning,
	Sandstorms,
	Snow,
	RebelCommand,
	TransportGroups,
	Count
};
inline constexpr std::size_t CampaignFeatureCount = static_cast<std::size_t>(CampaignFeature::Count);
static_assert(CampaignFeatureCount <= 64, "a campaign keeps its features in 64 bits");

// Mini events are missing on purpose: their Lua scripts wait for a click, which a
// server cannot give, so a co-op campaign never has them.
inline constexpr std::array<std::string_view, CampaignFeatureCount> CampaignFeatureNames{
	"new-chance-to-hit",
	"drop-all",
	"drop-all-damaged",
	"suppression",
	"drassen-counterattack",
	"aggressive-ai",
	"aggressive-ai-2",
	"intel",
	"prisoners",
	"mine-workers",
	"enemy-ambushes",
	"enemy-assassins",
	"enemy-roles",
	"enemy-medics",
	"enemy-officers",
	"enemy-generals",
	"kerberus",
	"food",
	"disease",
	"dynamic-opinions",
	"dynamic-dialogue",
	"strategic-division",
	"enemy-helicopters",
	"enemy-vehicles-move",
	"zombies",
	"bloodcat-raids",
	"bandit-raids",
	"zombie-raids",
	"militia-volunteers",
	"militia-tactical-command",
	"militia-strategic-command",
	"militia-sector-equipment",
	"militia-resources",
	"close-combat",
	"improved-interrupts",
	"overheating",
	"rain",
	"lightning",
	"sandstorms",
	"snow",
	"rebel-command",
	"transport-groups"
};

constexpr std::uint64_t CampaignFeatureBit(CampaignFeature feature) noexcept
{
	return std::uint64_t{1} << static_cast<unsigned>(feature);
}
inline constexpr std::uint64_t AllCampaignFeatures =
	CampaignFeatureCount == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << CampaignFeatureCount) - 1;

// Switches one feature as the check boxes of stock's features screen do: the other half
// of a pair that excludes each other goes off, a part switches its whole on, and a
// whole that goes off takes its parts along.
constexpr std::uint64_t SwitchCampaignFeature(std::uint64_t on, CampaignFeature feature, bool value) noexcept
{
	using F = CampaignFeature;
	constexpr auto bit = [](F which) { return CampaignFeatureBit(which); };
	if (value)
	{
		switch (feature)
		{
			case F::DropAll: on &= ~bit(F::DropAllDamaged); break;
			case F::DropAllDamaged: on &= ~bit(F::DropAll); break;
			case F::AggressiveAi: on &= ~bit(F::AggressiveAi2); break;
			case F::AggressiveAi2: on &= ~bit(F::AggressiveAi); break;
			case F::MilitiaResources: on &= ~bit(F::MilitiaSectorEquipment); break;
			case F::MilitiaSectorEquipment: on &= ~bit(F::MilitiaResources); break;
			case F::EnemyMedics:
			case F::EnemyOfficers:
			case F::EnemyGenerals: on |= bit(F::EnemyRoles); break;
			case F::DynamicDialogue: on |= bit(F::DynamicOpinions); break;
			case F::EnemyHelicopters: on |= bit(F::StrategicDivision); break;
			case F::ZombieRaids: on |= bit(F::Zombies); break;
			case F::Lightning: on |= bit(F::Rain); break;
			default: break;
		}
		return on | bit(feature);
	}
	switch (feature)
	{
		case F::EnemyRoles: on &= ~(bit(F::EnemyMedics) | bit(F::EnemyOfficers) | bit(F::EnemyGenerals)); break;
		case F::DynamicOpinions: on &= ~bit(F::DynamicDialogue); break;
		case F::StrategicDivision: on &= ~bit(F::EnemyHelicopters); break;
		case F::Zombies: on &= ~bit(F::ZombieRaids); break;
		case F::Rain: on &= ~bit(F::Lightning); break;
		default: break;
	}
	return on & ~bit(feature);
}

#endif
