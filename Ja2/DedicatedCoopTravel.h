#ifndef JA2_DEDICATED_COOP_TRAVEL_H
#define JA2_DEDICATED_COOP_TRAVEL_H

#include <Engine/Adapters/JA2/StrategicGroup.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <array>
#include <cstdint>

struct GROUP;

enum class DedicatedCoopTravelPlanCode : std::uint8_t
{
	Planned, HostUnavailable, InvalidDestination, GroupUnavailable, Busy,
	UnsupportedGroup, NativeRejected, NoRoute, InvalidRoute
};
struct DedicatedCoopTravelPlanningResult
{
	DedicatedCoopTravelPlanCode code = DedicatedCoopTravelPlanCode::HostUnavailable;
	TacticalEntityId blockedActor{};
	std::int8_t nativeError = 0;
	// With NativeRejected: stock's sentence for it (pMapErrorString), or -1, and
	// the blocked actor's place in the replicated squad.
	std::int8_t nativeSentence = -1;
	std::uint8_t blockedMember = 0;
};
struct DedicatedCoopTravelSector
{
	std::uint8_t x = 0, y = 0;
	std::uint32_t minutesFromPrevious = 0;
};
struct DedicatedCoopTravelPlan
{
	StrategicGroupId group{};
	std::uint32_t observedWorldSeconds = 0, totalMinutes = 0;
	std::uint16_t sectorCount = 0, memberCount = 0;
	// Includes the origin. Each subsequent entry is one native adjacent leg.
	std::array<DedicatedCoopTravelSector, 256> sectors{};
	std::array<TacticalEntityId, 256> members{};
	// The squad is on the road already: it goes on to sectors[1], and the way from
	// there on is new.
	bool onTheRoad = false;
};

// The vehicle whose group this is, when it drives on the ground; -1 for a squad on foot,
// Skyrider's helicopter and a wreck.
std::int32_t DedicatedCoopRoadVehicleOf(const GROUP& group) noexcept;

// Main-thread, read-only preflight of a surface group in an established worldless
// campaign, on foot or in a vehicle on the ground, idle or on its way to the
// next sector. Checks actual members, not GUI selections.
// Native terrain/weight/trait/quest/fatigue rules remain authoritative. Does not
// grant peer authority, reserve a route, create events or initiate movement.
// Every failure leaves output unchanged; callers must revalidate before commit.
DedicatedCoopTravelPlanningResult PlanDedicatedCoopTravel(StrategicGroupId group,
	std::uint8_t destinationX, std::uint8_t destinationY, DedicatedCoopTravelPlan& output) noexcept;

// Longest route a single travel order may name (origin included).
inline constexpr std::uint16_t MaximumDedicatedCoopTravelSectors = 64;
enum class DedicatedCoopTravelStartCode : std::uint8_t
{
	Started, PreflightRejected, AdjacentSectorRequired, NativeInteractionRequired,
	EventConflict, AllocationFailure, EventQueueFailure
};
struct DedicatedCoopTravelStartResult
{
	DedicatedCoopTravelStartCode code = DedicatedCoopTravelStartCode::PreflightRejected;
	DedicatedCoopTravelPlanningResult preflight{};
	std::uint32_t arrivalMinutes = 0;
};
// Native main-thread commit, not a peer authority grant. Replans from current
// state; commits the first leg of the native route and its waypoints (the
// native arrival processing continues each later leg), and stock's delay of an
// enemy group that comes the other way. Tactical/pre-battle contexts require a
// separate native interaction boundary.
// A squad on the road keeps its present leg and that leg's arrival event; only the
// way after it changes. The destination may be the sector it is walking to (it
// stops there) or the one it came from (it turns round there).
// All resources/events are prepared before mutation. A rejection starts no
// movement and preserves existing events/identities, actor paths and clocks.
// Success schedules the normal native arrival callback, without advancing time.
DedicatedCoopTravelStartResult StartDedicatedCoopTravel(StrategicGroupId group,
	std::uint8_t destinationX, std::uint8_t destinationY) noexcept;
#endif
