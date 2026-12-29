#ifndef MULTIPLAYER_COOP_CAMPAIGN_RULES_H
#define MULTIPLAYER_COOP_CAMPAIGN_RULES_H

#include "CoopBook.h"
#include "CoopItemRecord.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// How this campaign is played, as far as a screen draws or words it differently: stock's
// new-game choices (gGameOptions) and the switches of the server's own Ja2_Options.INI
// that change what a panel, a weight or a tooltip says. One page, sent once.
//
// A new choice needs one field and one line in Each(), at the end of its group.
namespace CoopSession
{
inline constexpr std::size_t CoopCampaignRulesStats = 11;

struct CoopCampaignRules
{
	// The new-game screen.
	std::uint8_t gunNut = 0, airStrikes = 0, style = 0, difficulty = 0, turnTimeLimit = 0, ironMan = 0, ironManMode = 0;
	std::uint8_t bobbyQuality = 0, bobbyQuantity = 0, itemProgress = 0;
	std::uint8_t newInventory = 0, newAttachments = 0, squadSize = 6, newTraits = 0;
	// The server's options.
	std::uint8_t food = 0, disease = 0, diseaseOnItems = 0, overheating = 0, scopeModes = 0, weaponResting = 0,
		advancedRepair = 0, camouflageRemoval = 0, camouflageFaces = 0, backgrounds = 0, opinions = 0, inventoryCosts = 0,
		newChanceToHit = 0, newInterrupts = 0, climbWalls = 0, ammoWeight = 0, vehicleInventory = 0, backpackOwner = 0,
		delayedGrenades = 0;
	std::uint8_t externalFeeding = 0, alternativeHolding = 0;
	float weightDivisor = 1.0f, strengthToLift = 1.0f;
	std::int32_t gunDamage = 0, meleeDamage = 0, explosivesDamage = 0, gunRange = 0;
	// Level, health, strength, dexterity, agility, wisdom, leadership, marksmanship,
	// explosives, medical, mechanical: how much practice makes one point.
	std::array<std::uint16_t, CoopCampaignRulesStats> practice{};

	template <class Rules, class Visit>
	static void Each(Rules& rules, Visit&& visit)
	{
		for (auto* const choice : {&rules.gunNut, &rules.airStrikes, &rules.style, &rules.difficulty, &rules.turnTimeLimit,
				&rules.ironMan, &rules.ironManMode, &rules.bobbyQuality, &rules.bobbyQuantity, &rules.itemProgress,
				&rules.newInventory, &rules.newAttachments, &rules.squadSize, &rules.newTraits,
				&rules.food, &rules.disease, &rules.diseaseOnItems, &rules.overheating, &rules.scopeModes, &rules.weaponResting,
				&rules.advancedRepair, &rules.camouflageRemoval, &rules.camouflageFaces, &rules.backgrounds, &rules.opinions,
				&rules.inventoryCosts, &rules.newChanceToHit, &rules.newInterrupts, &rules.climbWalls, &rules.ammoWeight,
				&rules.vehicleInventory, &rules.backpackOwner, &rules.delayedGrenades, &rules.externalFeeding,
				&rules.alternativeHolding}) visit(*choice);
		visit(rules.weightDivisor);
		visit(rules.strengthToLift);
		for (auto* const number : {&rules.gunDamage, &rules.meleeDamage, &rules.explosivesDamage, &rules.gunRange}) visit(*number);
		for (auto& points : rules.practice) visit(points);
	}
};

// What a client can play by: anything else would index stock's tables outside their ends
// or divide by nothing.
inline bool ValidCoopCampaignRules(const CoopCampaignRules& rules) noexcept
{
	return rules.newInventory <= 1 && rules.newAttachments <= 1 && rules.squadSize >= 1 && rules.squadSize <= 10 &&
		rules.newTraits <= 1 && rules.weightDivisor > 0.0f && rules.strengthToLift > 0.0f;
}

namespace CoopCampaignRulesDetail
{
struct Write
{
	CoopBookWriter& page;
	void operator()(const std::uint8_t& value) const { page.u8(value); }
	void operator()(const std::uint16_t& value) const { page.u16(value); }
	void operator()(const std::int32_t& value) const { page.i32(value); }
	void operator()(const float& value) const { page.u32(CoopItemDetail::FloatBits(value)); }
};
struct Read
{
	CoopBookReader& page;
	void operator()(std::uint8_t& value) const { value = page.u8(); }
	void operator()(std::uint16_t& value) const { value = page.u16(); }
	void operator()(std::int32_t& value) const { value = page.i32(); }
	void operator()(float& value) const { value = CoopItemDetail::BitsFloat(page.u32()); }
};
}

inline std::vector<std::uint8_t> WriteCoopCampaignRules(const CoopCampaignRules& rules)
{
	CoopBookWriter page;
	CoopCampaignRules::Each(rules, CoopCampaignRulesDetail::Write{page});
	return page.bytes();
}

inline bool ReadCoopCampaignRules(const std::vector<std::uint8_t>& bytes, CoopCampaignRules& output)
{
	CoopBookReader page(bytes);
	CoopCampaignRules rules;
	CoopCampaignRules::Each(rules, CoopCampaignRulesDetail::Read{page});
	if (!page.done() || !ValidCoopCampaignRules(rules)) return false;
	output = rules;
	return true;
}
}

#endif
