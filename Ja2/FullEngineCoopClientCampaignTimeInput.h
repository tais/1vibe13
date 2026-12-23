#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CAMPAIGN_TIME_INPUT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CAMPAIGN_TIME_INPUT_H
#include <Multiplayer/CoopCampaignTime.h>

// The status line for the server's answer to a time request. The requests
// come from stock's time controls under the map (FullEngineCoopClientMapTime,
// S3); the P, 1, 2 and 3 keys are gone (S5a).
inline const wchar_t* FullEngineCoopClientCampaignTimeOutcomeText(CoopSession::CoopCampaignTimeOutcome outcome) noexcept
{
	switch (outcome)
	{
		case CoopSession::CoopCampaignTimeOutcome::Applied: return L"Time setting applied by the server.";
		case CoopSession::CoopCampaignTimeOutcome::NotLeader: return L"Only the designated time leader can change strategic time.";
		case CoopSession::CoopCampaignTimeOutcome::Unavailable: return L"Time controls are available only in worldless strategic state.";
		case CoopSession::CoopCampaignTimeOutcome::Stale: return L"Time state changed. Review the clock and press again if appropriate.";
		case CoopSession::CoopCampaignTimeOutcome::NativeBlocked: return L"Native gameplay blocked this speed change (event, dialogue, battle or pause lock).";
		// Stock's box has said these (FullEngineCoopClientMapTimeLead).
		case CoopSession::CoopCampaignTimeOutcome::NoUsableMercs: return L"Refused: hire new mercs first.";
		case CoopSession::CoopCampaignTimeOutcome::InfestedMine: return L"Refused: mercs are in an infested mine.";
		case CoopSession::CoopCampaignTimeOutcome::NotReady: return L"Campaign synchronization is required before changing time.";
	}
	return L"Unknown time-control result.";
}
#endif
