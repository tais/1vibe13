#include "DedicatedCoopLandingZone.h"
#include "Campaign Types.h"
#include "Game Clock.h"
#include "Map Screen Interface Map.h"
#include "Merc Hiring.h"
#include "Strategic Movement.h"
#include "strategic.h"
#include "strategicmap.h"

CoopSession::CoopCampaignLandingRefusal MoveDedicatedCoopLandingZone(std::uint64_t seen, std::uint8_t x,
	std::uint8_t y) noexcept
{
	using Refusal = CoopSession::CoopCampaignLandingRefusal;
	if (DidGameJustStart()) return Refusal::JustStarted;
	if (seen != CoopSession::PackCoopCampaignLandingZone(static_cast<std::uint8_t>(gsMercArriveSectorX),
		static_cast<std::uint8_t>(gsMercArriveSectorY))) return Refusal::MovedAlready;
	if (x < MINIMUM_VALID_X_COORDINATE || x > MAXIMUM_VALID_X_COORDINATE || y < MINIMUM_VALID_Y_COORDINATE ||
		y > MAXIMUM_VALID_Y_COORDINATE || !IsTheCursorAllowedToHighLightThisSector(x, y) ||
		SectorInfo[SECTOR(x, y)].ubTraversability[THROUGH_STRATEGIC_MOVE] == GROUNDBARRIER) return Refusal::ClosedSector;
	if (StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].usAirType & AIRSPACE_ENEMY_ACTIVE) return Refusal::EnemyAirspace;
	gsMercArriveSectorX = x;
	gsMercArriveSectorY = y;
	UpdateAnyInTransitMercsWithGlobalArrivalSector();
	return Refusal::None;
}
