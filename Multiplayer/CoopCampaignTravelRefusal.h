#ifndef JA2_COOP_CAMPAIGN_TRAVEL_REFUSAL_H
#define JA2_COOP_CAMPAIGN_TRAVEL_REFUSAL_H

#include "CoopCampaignAction.h"

#include <cstdint>
#include <optional>

namespace CoopSession
{
// Why stock will not let a squad travel, carried in a travel order's native
// detail: the number of stock's own sentence (pMapErrorString; "%s is too
// injured to travel!") and the squad member it is about, by their place in the
// replicated squad at the result's groups revision. Any other refusal keeps its
// plain code, which never sets the top bit.
struct CoopCampaignTravelRefusal
{
	std::uint8_t sentence = 0, member = 0;
};
// The highest sentence stock's movement check gives (the robot's).
inline constexpr std::uint8_t MaximumCoopCampaignTravelSentence = 49;

inline std::uint16_t EncodeCoopCampaignTravelRefusal(CoopCampaignTravelRefusal refusal) noexcept
{
	if (refusal.sentence > MaximumCoopCampaignTravelSentence || refusal.member > 0x7F) return 0;
	return static_cast<std::uint16_t>(0x8000u | (unsigned(refusal.member) << 8) | refusal.sentence);
}
inline std::optional<CoopCampaignTravelRefusal> ReadCoopCampaignTravelRefusal(
	const CoopCampaignActionResult& result) noexcept
{
	if (result.request.action != CoopCampaignAction::Travel ||
		result.outcome != CoopCampaignActionOutcome::NativeRejected || (result.nativeDetail & 0x8000u) == 0)
		return {};
	const CoopCampaignTravelRefusal refusal{static_cast<std::uint8_t>(result.nativeDetail & 0xFFu),
		static_cast<std::uint8_t>((result.nativeDetail >> 8) & 0x7Fu)};
	if (refusal.sentence > MaximumCoopCampaignTravelSentence) return {};
	return refusal;
}
}

#endif
