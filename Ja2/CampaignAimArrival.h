#ifndef JA2_CAMPAIGN_AIM_ARRIVAL_H
#define JA2_CAMPAIGN_AIM_ARRIVAL_H

#include <cstdint>
#include <Engine/Adapters/JA2/CampaignEventQueue.h>
#include <Engine/Adapters/JA2/StrategicGroup.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>

struct CampaignAimArrivalRequest
{
	CampaignEventId event{};
	TacticalEntityId actor{};
};

enum class CampaignAimArrivalError : std::uint8_t
{
	None,
	UnsupportedCampaignState,
	InvalidActor,
	InvalidProfile,
	UnsupportedProfile,
	InvalidEvent,
	InvalidPendingState,
	InvalidLandingZone,
	NoSafeLandingZone,
	TimeOutOfRange,
	SquadAssignmentFailed,
	EventSchedulingFailed,
	PostconditionFailed,
	NativeFailure
};

struct CampaignAimArrivalResult
{
	CampaignAimArrivalError error = CampaignAimArrivalError::NativeFailure;
	bool mutationMayHaveStarted = false;
	TacticalEntityId actor{};
	StrategicGroupId group{};
	std::uint8_t landingX = 0, landingY = 0;
	std::uint32_t contractEndMinute = 0;

	explicit operator bool() const noexcept
	{
		return error == CampaignAimArrivalError::None && actor.valid() && group.valid();
	}
};

// Executes the shared native arrival callback for one exact currently due
// delayed-hire event and its exact live ordinary AIM actor, in an established
// Arulco campaign: worldless, or beside a loaded world in another sector with
// no battle (ClassifyCampaignAimLanding). John Kulba's missed-flight lifecycle
// is excluded.
// The event remains owned by the native dispatcher, which may retire it only
// after success. Repeated application cannot arrive or assign the actor twice.
//
// Suppresses the modal reroute notice and immediate ScreenMsg arrival notice.
// Native contract, squad/group, dialogue/opinion and Lua effects are retained;
// the normal campaign pump must drain their state before a checkpoint.
//
// Any failure is terminal for the dispatching authority: the dispatcher may
// already have changed the clock or begun its event even when this function's
// mutationMayHaveStarted is false. No rollback or retry is provided.
CampaignAimArrivalResult ArriveAimMercChecked(
	const CampaignAimArrivalRequest& request) noexcept;

// Where a due landing goes (wall 4). Stock places a merc whose landing sector
// is not loaded on the strategic map, and drops one into the loaded sector by
// helicopter, which co-op cannot do yet. A landing into the loaded sector, or
// during a battle in the loaded world, therefore waits.
enum class CampaignAimLandingPath : std::uint8_t
{
	Arrive,                  // no world loaded: the checked arrival
	ArriveBesideLoadedWorld, // the world stays loaded; the landing is elsewhere
	WaitForMap,              // the landing sector is loaded, must be rerouted, or nobody holds the world
	WaitForBattle            // combat or enemies in the loaded world
};
struct CampaignAimLandingState
{
	bool worldLoaded = false;
	bool battle = false;
	// Stock's current-sector test: the same x and y, and the surface.
	bool landingIsLoadedSector = false;
	// An enemy-held landing zone: stock reroutes it, possibly into the loaded
	// sector, and moves every merc in transit with it.
	bool landingNeedsReroute = false;
	// A live merc of ours stands in the loaded sector. Stock's squad placement
	// (SetGroupSectorValue) unloads a world that nobody holds, from inside the
	// arrival; a held world is kept.
	bool loadedSectorHeld = false;
};
constexpr CampaignAimLandingPath ClassifyCampaignAimLanding(
	const CampaignAimLandingState& state) noexcept
{
	return !state.worldLoaded ? CampaignAimLandingPath::Arrive :
		state.battle ? CampaignAimLandingPath::WaitForBattle :
		state.landingIsLoadedSector || state.landingNeedsReroute || !state.loadedSectorHeld ?
			CampaignAimLandingPath::WaitForMap : CampaignAimLandingPath::ArriveBesideLoadedWorld;
}
// The pending contract end moves as stock's arrival formula moves:
// end(m) = midnight(m) + days * 1440 + hour(m) * 60, which is m without its
// minutes plus the contract days. A later landing never shortens it.
constexpr std::uint64_t ShiftedPendingAimContractEnd(std::uint64_t pendingEnd,
	std::uint64_t fromMinute, std::uint64_t toMinute) noexcept
{
	return toMinute < fromMinute ? pendingEnd :
		pendingEnd + (toMinute - toMinute % 60) - (fromMinute - fromMinute % 60);
}
// The native facts for ClassifyCampaignAimLanding. Reads only; an invalid
// landing zone counts as the loaded sector, so it can never arrive.
CampaignAimLandingState CaptureCampaignAimLandingState() noexcept;
// True when the request's delayed-hire event is behind the clock. A warp that
// skips events (stock's auto-bandage and autoresolve, the map-edge crossing)
// leaves a landing overdue; the arrival needs the exact time, so an overdue
// landing is booked again whatever its path. Reads only.
bool CampaignAimArrivalOverdue(const CampaignAimArrivalRequest& request) noexcept;

struct CampaignAimArrivalPostponement
{
	CampaignAimArrivalError error = CampaignAimArrivalError::NativeFailure;
	bool mutationMayHaveStarted = false;
	CampaignAimLandingPath path = CampaignAimLandingPath::Arrive;
	bool overdue = false;
	TacticalEntityId actor{};
	CampaignEventId event{};
	std::uint32_t fromMinute = 0, toMinute = 0;
	std::int32_t contractEndMinute = 0;

	explicit operator bool() const noexcept
	{
		return error == CampaignAimArrivalError::None && actor.valid() && event.valid();
	}
};

// Books one exact due (or overdue) delayed-hire event again for the next game
// minute, only while ClassifyCampaignAimLanding says the landing must wait, or
// when the event is overdue (CampaignAimArrivalOverdue), whatever the path.
// Same proofs as the arrival, except that the event may be overdue. The new
// event is booked first; then the actor's arrival time and the pending
// contract end move (ShiftedPendingAimContractEnd; a 14-day contract's
// sign-elsewhere time with it). The executing event stays owned by the native
// dispatcher, which retires it after this returns: one event is left, so the
// merc cannot arrive twice. No money, history or dialogue is touched. A
// failure after mutationMayHaveStarted is terminal, like the arrival's.
CampaignAimArrivalPostponement PostponeAimMercArrivalChecked(
	const CampaignAimArrivalRequest& request) noexcept;

#endif
