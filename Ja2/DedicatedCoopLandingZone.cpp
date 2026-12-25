#include "DedicatedCoopLandingZone.h"
#include "Campaign Types.h"
#include "Game Clock.h"
#include "Map Screen Interface Map.h"
#include "Merc Hiring.h"
#include "Strategic Movement.h"
#include "strategic.h"
#include "strategicmap.h"
#include <cstdio>

CoopSession::CoopCampaignLandingRefusal MoveDedicatedCoopLandingZone(const CoopSession::CoopCampaignLandingMove& move) noexcept
{
	using Refusal = CoopSession::CoopCampaignLandingRefusal;
	if (!CoopSession::ValidCoopCampaignLandingMove(move)) return Refusal::ClosedSector;
	if (DidGameJustStart()) return Refusal::JustStarted;
	if (move.seenX != gsMercArriveSectorX || move.seenY != gsMercArriveSectorY) return Refusal::MovedAlready;
	if (!IsTheCursorAllowedToHighLightThisSector(move.x, move.y) ||
		SectorInfo[SECTOR(move.x, move.y)].ubTraversability[THROUGH_STRATEGIC_MOVE] == GROUNDBARRIER)
		return Refusal::ClosedSector;
	if (StrategicMap[CALCULATE_STRATEGIC_INDEX(move.x, move.y)].usAirType & AIRSPACE_ENEMY_ACTIVE)
		return Refusal::EnemyAirspace;
	gsMercArriveSectorX = move.x;
	gsMercArriveSectorY = move.y;
	UpdateAnyInTransitMercsWithGlobalArrivalSector();
	return Refusal::None;
}

CoopSession::CoopBookAnswer RunDedicatedCoopLandingZoneOrder(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order)
{
	using Outcome = CoopSession::CoopBookOutcome;
	using Refusal = CoopSession::CoopCampaignLandingRefusal;
	CoopSession::CoopCampaignLandingMove move;
	if (!CoopSession::ReadCoopCampaignLandingMove(order.bytes, move)) return CoopSession::MakeCoopBookAnswer(Outcome::Invalid);
	if (!view.strategic && !view.tactical) return CoopSession::MakeCoopBookAnswer(Outcome::NotNow);
	const Refusal refusal = MoveDedicatedCoopLandingZone(move);
	std::printf("[dedicated] landing zone (%u,%u) to (%u,%u): %s %u\n", unsigned{move.seenX}, unsigned{move.seenY},
		unsigned{move.x}, unsigned{move.y}, refusal == Refusal::None ? "moved" : "refused", static_cast<unsigned>(refusal));
	std::fflush(stdout);
	// The client has stock's words for enemy airspace, by this detail.
	return CoopSession::MakeCoopBookAnswer(refusal == Refusal::None ? Outcome::Applied : refusal == Refusal::JustStarted ?
		Outcome::NotNow : refusal == Refusal::MovedAlready ? Outcome::Stale : Outcome::Refused, nullptr,
		static_cast<std::uint32_t>(refusal));
}
