#ifndef JA2_FULL_ENGINE_COOP_CLIENT_SURRENDER_INPUT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_SURRENDER_INPUT_H

#include <Multiplayer/CoopCampaignAction.h>
#include <array>
#include <optional>

// Presentation-only answer to the enemy's surrender offer (11.25): stock's
// YES/NO box answers on a fresh press of its key or a click on its button, so
// key repeat, a key held from before, stale state and reconnect cannot answer
// an offer. The request's authentication/revisions are filled by Client.
class FullEngineCoopClientSurrenderInput
{
public:
	enum class Key : unsigned { None, Fight, Surrender, Count };
	void reset() noexcept { *this = {}; }
	void synchronize(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, bool enabled, bool pending) noexcept
	{
		const bool valid = status && groups && CoopSession::ValidCoopCampaignStatus(*status) &&
			CoopSession::ValidCoopCampaignGroups(*groups) && groups->sessionEpoch == status->sessionEpoch && status->surrenderOffer;
		offer_ = valid ? status->surrenderOffer : 0;
		enabled_ = enabled && valid && !pending;
	}
	std::optional<CoopSession::CoopCampaignActionRequest> handle(Key key, bool down, bool up,
		const CoopSession::CoopCampaignStatus* status, const CoopSession::CoopCampaignGroups* groups,
		bool enabled, bool pending) noexcept
	{
		synchronize(status, groups, enabled, pending);
		const auto index = static_cast<unsigned>(key);
		if (key == Key::None || index >= held_.size()) return {};
		if (up) { held_[index] = false; return {}; }
		if (!down) return {};
		const bool wasHeld = held_[index]; held_[index] = true;
		if (wasHeld || !enabled_) return {};
		CoopSession::CoopCampaignActionRequest request;
		request.action = key == Key::Fight ? CoopSession::CoopCampaignAction::DeclineSurrender :
			CoopSession::CoopCampaignAction::AcceptSurrender;
		request.decision = offer_;
		return request;
	}
	bool enabled() const noexcept { return enabled_; }
private:
	std::array<bool, static_cast<unsigned>(Key::Count)> held_{};
	std::uint64_t offer_ = 0;
	bool enabled_ = false;
};
#endif
