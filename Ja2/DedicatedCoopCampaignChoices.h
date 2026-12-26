#ifndef JA2_DEDICATED_COOP_CAMPAIGN_CHOICES_H
#define JA2_DEDICATED_COOP_CAMPAIGN_CHOICES_H

#include "CampaignFeatureNames.h"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

// What stock asks on its new-game screen, asked of the server's owner on the command
// line (docs/COOP_PLAYING.md). What is left out stays as the player's own single-player
// settings have it. Only a new campaign takes them: one that exists keeps what it
// started with.

// How a new campaign begins: at the laptop, where the players hire their own first
// mercs as in stock, or with four mercs that the server hires and lands by itself, as
// the test programs need it.
enum class DedicatedCoopCampaignOpening : std::uint8_t { Laptop, Starters };

struct DedicatedCoopCampaignChoices
{
	std::optional<std::uint8_t> difficulty;       // stock's levels, from 1
	std::optional<bool> newTraits;
	std::optional<bool> newInventory;
	std::optional<bool> newAttachments;
	std::optional<std::uint8_t> squadSize;        // 6, 8 or 10
	std::optional<std::uint8_t> style;            // stock's STYLE_: 0 realistic, 1 sci-fi
	std::optional<std::uint8_t> itemProgress;     // stock's ITEM_PROGRESS_: 0 very slow to 4 very fast
	std::optional<std::uint8_t> bobbyRayQuality;  // 1 to 10
	std::optional<std::uint8_t> bobbyRayQuantity; // 1 to 10
	std::optional<bool> tonsOfGuns;
	std::optional<std::uint8_t> extraDifficulty;  // 0 none, 1 soft iron man, 2 iron man, 3 extreme iron man
	// The 1.13 features named on the command line, and those of them that are on.
	std::uint64_t featuresNamed = 0;
	std::uint64_t featuresOn = 0;
};

enum class DedicatedCoopCampaignChoiceResult : std::uint8_t
{
	NotOne,   // no option about the new game
	Taken,
	Missing,  // no value
	Twice,
	Invalid
};

namespace DedicatedCoopCampaignChoiceDetail
{
struct Word { std::string_view word; std::uint8_t value; };

template <std::size_t Count>
constexpr const Word* Find(const Word (&words)[Count], std::string_view value) noexcept
{
	for (const Word& word : words)
		if (word.word == value) return &word;
	return nullptr;
}

inline bool Number(std::string_view value, unsigned lowest, unsigned highest, std::uint8_t& output) noexcept
{
	unsigned number = 0;
	const auto parsed = std::from_chars(value.data(), value.data() + value.size(), number);
	if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || number < lowest || number > highest) return false;
	output = static_cast<std::uint8_t>(number);
	return true;
}

template <std::size_t Count>
bool Choose(std::optional<std::uint8_t>& output, const Word (&words)[Count], std::string_view value,
	unsigned lowest = 1, unsigned highest = 0) noexcept
{
	std::uint8_t number = 0;
	if (const Word* const word = Find(words, value)) output = word->value;
	else if (highest >= lowest && Number(value, lowest, highest, number)) output = number;
	else return false;
	return true;
}

inline bool Choose(std::optional<bool>& output, std::string_view off, std::string_view on, std::string_view value) noexcept
{
	if (value != off && value != on) return false;
	output = value == on;
	return true;
}

// "disease:on,food:off": each named once, switched one after the other as on stock's
// features screen. A pair that excludes each other, both asked for, is a mistake.
inline bool ChooseFeatures(DedicatedCoopCampaignChoices& choices, std::string_view value) noexcept
{
	std::uint64_t named = 0, wanted = 0;
	while (true)
	{
		const std::size_t comma = value.find(',');
		const std::string_view part = value.substr(0, comma);
		const std::size_t colon = part.find(':');
		if (colon == std::string_view::npos) return false;
		const std::string_view name = part.substr(0, colon), state = part.substr(colon + 1);
		std::size_t row = 0;
		while (row < CampaignFeatureCount && CampaignFeatureNames[row] != name) ++row;
		if (row == CampaignFeatureCount || (state != "on" && state != "off")) return false;
		const std::uint64_t bit = CampaignFeatureBit(static_cast<CampaignFeature>(row));
		if (named & bit) return false;
		named |= bit;
		if (state == "on") wanted |= bit;
		if (comma == std::string_view::npos) break;
		value.remove_prefix(comma + 1);
	}
	// What the command line says must hold together as stock's screen would leave it.
	std::uint64_t on = 0;
	for (std::size_t row = 0; row < CampaignFeatureCount; ++row)
		if (wanted & (std::uint64_t{1} << row)) on = SwitchCampaignFeature(on, static_cast<CampaignFeature>(row), true);
	if ((on & named) != wanted) return false;
	choices.featuresNamed = named;
	choices.featuresOn = wanted;
	return true;
}
}

// One "--campaign-..." option with its value in lower case.
inline DedicatedCoopCampaignChoiceResult TakeDedicatedCoopCampaignChoice(
	DedicatedCoopCampaignChoices& choices, std::string_view name, std::string_view value) noexcept
{
	using Result = DedicatedCoopCampaignChoiceResult;
	using namespace DedicatedCoopCampaignChoiceDetail;
	static constexpr Word Difficulties[] = {{"novice", 1}, {"experienced", 2}, {"expert", 3}, {"insane", 4}};
	static constexpr Word SquadSizes[] = {{"6", 6}, {"8", 8}, {"10", 10}};
	static constexpr Word Styles[] = {{"realistic", 0}, {"scifi", 1}};
	static constexpr Word Speeds[] = {{"very-slow", 0}, {"slow", 1}, {"normal", 2}, {"fast", 3}, {"very-fast", 4}};
	static constexpr Word Selections[] = {{"normal", 1}, {"great", 2}, {"excellent", 4}, {"awesome", 10}};
	static constexpr Word Extras[] = {{"none", 0}, {"soft-iron-man", 1}, {"iron-man", 2}, {"extreme-iron-man", 3}};
	const auto one = [&](auto& choice, auto&& choose) {
		if (value.empty()) return Result::Missing;
		if (choice.has_value()) return Result::Twice;
		return choose(choice) ? Result::Taken : Result::Invalid;
	};
	if (name == "--campaign-difficulty")
		// A mod may have more levels than stock's four; the game checks the number.
		return one(choices.difficulty, [&](auto& to) { return Choose(to, Difficulties, value, 1, 255); });
	if (name == "--campaign-traits")
		return one(choices.newTraits, [&](auto& to) { return Choose(to, "old", "new", value); });
	if (name == "--campaign-inventory")
		return one(choices.newInventory, [&](auto& to) { return Choose(to, "old", "new", value); });
	if (name == "--campaign-attachments")
		return one(choices.newAttachments, [&](auto& to) { return Choose(to, "old", "new", value); });
	if (name == "--campaign-squad-size")
		return one(choices.squadSize, [&](auto& to) { return Choose(to, SquadSizes, value); });
	if (name == "--campaign-style")
		return one(choices.style, [&](auto& to) { return Choose(to, Styles, value); });
	if (name == "--campaign-item-progress")
		return one(choices.itemProgress, [&](auto& to) { return Choose(to, Speeds, value); });
	if (name == "--campaign-bobby-ray-quality")
		return one(choices.bobbyRayQuality, [&](auto& to) { return Choose(to, Selections, value, 1, 10); });
	if (name == "--campaign-bobby-ray-quantity")
		return one(choices.bobbyRayQuantity, [&](auto& to) { return Choose(to, Selections, value, 1, 10); });
	if (name == "--campaign-arsenal")
		return one(choices.tonsOfGuns, [&](auto& to) { return Choose(to, "reduced", "tons-of-guns", value); });
	if (name == "--campaign-extra-difficulty")
		return one(choices.extraDifficulty, [&](auto& to) { return Choose(to, Extras, value); });
	if (name == "--campaign-features")
	{
		if (value.empty()) return Result::Missing;
		if (choices.featuresNamed) return Result::Twice;
		return ChooseFeatures(choices, value) ? Result::Taken : Result::Invalid;
	}
	return Result::NotOne;
}

inline constexpr std::string_view DedicatedCoopCampaignChoiceOptions[] = {
	"--campaign-difficulty", "--campaign-traits", "--campaign-inventory", "--campaign-attachments",
	"--campaign-squad-size", "--campaign-style", "--campaign-item-progress", "--campaign-bobby-ray-quality",
	"--campaign-bobby-ray-quantity", "--campaign-arsenal", "--campaign-extra-difficulty", "--campaign-features"
};

// Stock offers new attachments only with the new inventory.
inline bool DedicatedCoopCampaignChoicesFit(const DedicatedCoopCampaignChoices& choices) noexcept
{
	return !(choices.newAttachments.value_or(false) && !choices.newInventory.value_or(true));
}

inline bool AnyDedicatedCoopCampaignChoice(const DedicatedCoopCampaignChoices& choices) noexcept
{
	return choices.difficulty || choices.newTraits || choices.newInventory || choices.newAttachments || choices.squadSize ||
		choices.style || choices.itemProgress || choices.bobbyRayQuality || choices.bobbyRayQuantity || choices.tonsOfGuns ||
		choices.extraDifficulty || choices.featuresNamed;
}

#endif
