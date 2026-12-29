#ifndef MULTIPLAYER_COOP_CAMPAIGN_HIRE_H
#define MULTIPLAYER_COOP_CAMPAIGN_HIRE_H

#include "CoopCampaignEconomy.h"

namespace CoopSession
{
// What a player's laptop order (CoopLaptopOrders.h) becomes on the server: the terms, and the
// balance and the offers they were read against.
struct CoopCampaignHireRequest
{
	std::uint64_t sessionEpoch = 0, economyRevision = 0, quoteRevision = 0;
	std::uint16_t profile = 0;
	std::uint8_t days = 0;
	bool buyGear = false;
};
inline bool ValidCoopCampaignHireRequest(const CoopCampaignHireRequest& request) noexcept
{
	return request.sessionEpoch && request.economyRevision && request.quoteRevision &&
		request.profile <= 254 && (request.days == 1 || request.days == 7 || request.days == 14);
}
// Returns six for unsupported terms, so callers never silently price them as
// another contract. A missing gear choice is represented by its explicit flag.
inline std::size_t CoopCampaignHireChoiceIndex(std::uint8_t days, bool buyGear) noexcept
{
	return days == 1 ? (buyGear ? 1 : 0) : days == 7 ? (buyGear ? 3 : 2) : days == 14 ? (buyGear ? 5 : 4) : 6;
}
inline const CoopCampaignAimQuote* FindCoopCampaignAimQuote(const CoopCampaignAimQuotes& quotes, std::uint16_t profile) noexcept
{
	if (quotes.quoteCount > quotes.quotes.size()) return nullptr;
	for (std::size_t i = 0; i < quotes.quoteCount; ++i) if (quotes.quotes[i].profile == profile) return &quotes.quotes[i];
	return nullptr;
}
}
#endif
