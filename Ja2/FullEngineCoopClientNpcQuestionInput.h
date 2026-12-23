#ifndef JA2_FULL_ENGINE_COOP_CLIENT_NPC_QUESTION_INPUT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_NPC_QUESTION_INPUT_H

#include <Multiplayer/CoopCampaignAction.h>
#include <Multiplayer/CoopConversation.h>
#include <array>
#include <optional>

// Presentation-only answer to what somebody in the sector asks the squad, in
// stock's YES/NO box. As the surrender offer's: a fresh press of a key or a
// click answers; key repeat, a key held from before, an older question and a
// reconnect cannot. The request's authentication/revisions are filled by Client.
class FullEngineCoopClientNpcQuestionInput
{
public:
	enum class Key : unsigned { None, No, Yes, Count };
	void reset() noexcept { *this = {}; }
	// The question both records speak of: the status says that one stands, the
	// talk record has its identity and words. They arrive apart, so zero until
	// both are here.
	static std::uint32_t standing(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopConversation* conversation) noexcept
	{
		return status && conversation && CoopSession::ValidCoopCampaignStatus(*status) && status->npcQuestion &&
			CoopSession::ValidCoopConversation(*conversation) && conversation->sessionEpoch == status->sessionEpoch
			? conversation->question : 0;
	}
	// Before each event: a key held from an older question answers nothing.
	void ask(std::uint32_t question) noexcept { question_ = question; }
	void synchronize(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, bool enabled, bool pending) noexcept
	{
		enabled_ = enabled && !pending && question_ && status && groups && CoopSession::ValidCoopCampaignStatus(*status) &&
			CoopSession::ValidCoopCampaignGroups(*groups) && groups->sessionEpoch == status->sessionEpoch && status->npcQuestion;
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
		request.action = key == Key::Yes ? CoopSession::CoopCampaignAction::AnswerNpcYes :
			CoopSession::CoopCampaignAction::AnswerNpcNo;
		request.decision = question_;
		return request;
	}
	bool enabled() const noexcept { return enabled_; }
private:
	std::array<bool, static_cast<unsigned>(Key::Count)> held_{};
	std::uint32_t question_ = 0;
	bool enabled_ = false;
};
#endif
