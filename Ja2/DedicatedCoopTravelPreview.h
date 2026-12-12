#ifndef JA2_DEDICATED_COOP_TRAVEL_PREVIEW_H
#define JA2_DEDICATED_COOP_TRAVEL_PREVIEW_H

#include <Multiplayer/CoopCampaignTravelPreview.h>

#include <cstdint>

// The dedicated server's answer to a travel preview (map E1): the route and
// the minutes stock's ETA box shows while a squad's route is plotted, from
// the travel order's own read-only planner (PlanDedicatedCoopTravel) for the
// real squad, with nothing changed. `groupsRevision` is the revision of the
// groups record the players were last sent, zero while there is none. Any
// player may ask about any squad, as any player may order its travel. Main
// thread only.
CoopSession::CoopCampaignTravelPreviewResult AnswerDedicatedCoopTravelPreview(
	const CoopSession::CoopCampaignTravelPreviewRequest& request, std::uint64_t groupsRevision) noexcept;

#endif
