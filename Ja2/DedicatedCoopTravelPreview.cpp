#include "DedicatedCoopTravelPreview.h"

#include "DedicatedCoopTravel.h"

#include <cstddef>

static_assert(CoopSession::MaximumCoopCampaignTravelPreviewSectors == MaximumDedicatedCoopTravelSectors,
	"a preview names exactly the routes one travel order may take");
static_assert(static_cast<unsigned>(DedicatedCoopTravelPlanCode::InvalidRoute) <=
	CoopSession::MaximumCoopCampaignTravelPreviewPlanCode, "every plan code fits the preview's");

CoopSession::CoopCampaignTravelPreviewResult AnswerDedicatedCoopTravelPreview(
	const CoopSession::CoopCampaignTravelPreviewRequest& request, std::uint64_t groupsRevision) noexcept
{
	using Outcome = CoopSession::CoopCampaignTravelPreviewOutcome;
	CoopSession::CoopCampaignTravelPreviewResult result;
	result.request = request;
	// No groups record yet: there is nothing the players could have plotted on.
	if (!groupsRevision) return result;
	result.groupsRevision = groupsRevision;
	// The player plotted on another groups record; the client asks again with
	// the one it is sent next.
	if (request.groupsRevision != groupsRevision)
	{
		result.outcome = Outcome::Stale;
		return result;
	}
	DedicatedCoopTravelPlan plan;
	const DedicatedCoopTravelSector from{request.fromX, request.fromY};
	const DedicatedCoopTravelPlanningResult planned =
		PlanDedicatedCoopTravel(request.group, request.destinationX, request.destinationY, plan,
			request.fromX ? &from : nullptr);
	result.planCode = static_cast<std::uint8_t>(planned.code);
	result.nativeError = planned.nativeError;
	// No campaign map to plan on (a sector is being loaded, say).
	if (planned.code == DedicatedCoopTravelPlanCode::HostUnavailable) return result;
	// The planner refuses the squad or the destination, or the route is longer
	// than one travel order may name (DedicatedCoopTravelCommit.cpp refuses it):
	// that refusal keeps the plan code Planned.
	if (planned.code != DedicatedCoopTravelPlanCode::Planned || plan.sectorCount < 2 ||
		plan.sectorCount > CoopSession::MaximumCoopCampaignTravelPreviewSectors)
	{
		result.outcome = Outcome::Refused;
		return result;
	}
	result.outcome = Outcome::Planned;
	result.totalMinutes = plan.totalMinutes;
	result.sectorCount = static_cast<std::uint8_t>(plan.sectorCount);
	for (std::size_t index = 0; index < plan.sectorCount; ++index)
		result.sectors[index] = {plan.sectors[index].x, plan.sectors[index].y, plan.sectors[index].minutesFromPrevious};
	return result;
}
