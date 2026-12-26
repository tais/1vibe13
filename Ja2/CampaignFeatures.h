#ifndef JA2_CAMPAIGN_FEATURES_H
#define JA2_CAMPAIGN_FEATURES_H

#include "CampaignFeatureNames.h"

// The features the game runs with now, read from the options the game itself asks
// (stock's features screen, or without it Ja2_Options.INI), and the other way round.
std::uint64_t ReadCampaignFeatures() noexcept;
// Sets what differs and leaves the rest alone, so a finer value from Ja2_Options.INI,
// such as a suppression of 75 percent, stands as long as its feature stays on.
void ApplyCampaignFeatures(std::uint64_t on, std::uint64_t which = AllCampaignFeatures) noexcept;

// The flag of stock's features screen (FF_...) that switches this feature.
int CampaignFeatureFlag(CampaignFeature feature) noexcept;

// A co-op campaign keeps the features it started with in its own options
// (GAME_OPTIONS), because Ja2_Options.INI and the features file belong to the player
// and may change between two evenings. A save without them takes the files as before.
void KeepCampaignFeatures() noexcept;
bool RestoreCampaignFeatures() noexcept;

// Zombies are a switch among the player's own settings. Before those are written the
// switch goes back to what the player had, whatever the campaign plays with.
void ReturnPlayersOwnFeatures() noexcept;

#endif
