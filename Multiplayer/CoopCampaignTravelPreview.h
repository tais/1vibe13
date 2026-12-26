#ifndef MULTIPLAYER_COOP_CAMPAIGN_TRAVEL_PREVIEW_H
#define MULTIPLAYER_COOP_CAMPAIGN_TRAVEL_PREVIEW_H

#include "CoopCampaignGroups.h"
#include "CoopSessionProtocol.h"
#include <Engine/Adapters/JA2/StrategicGroup.h>
#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
// What stock's ETA box shows while a squad's route is plotted (map E1;
// mapscreen.cpp, DisplayGroundEta): the minutes the route takes. They come
// from the squad's load, traits and backgrounds (Strategic Movement.cpp,
// GetSectorMvtTimeForGroup), which a passive client has not got, so it asks
// the authority. The authority plans the real squad's route with the travel
// order's own read-only planner and changes nothing. One request per player
// is in flight at a time; the answer goes to that player only.
inline constexpr const char* CoopCampaignTravelPreviewRequestMessageName = "coop.campaign.travel.preview.request";
inline constexpr const char* CoopCampaignTravelPreviewResultMessageName = "coop.campaign.travel.preview.result";
inline constexpr std::size_t CoopCampaignTravelPreviewRequestWireSize = 40;
// The longest route one travel order may name, origin included (the commit's
// MaximumDedicatedCoopTravelSectors); a longer plan is refused.
inline constexpr std::size_t MaximumCoopCampaignTravelPreviewSectors = 64;
inline constexpr std::size_t CoopCampaignTravelPreviewSectorWireSize = 6;
inline constexpr std::size_t CoopCampaignTravelPreviewResultHeaderWireSize = 56;
inline constexpr std::size_t CoopCampaignTravelPreviewResultWireSize =
	CoopCampaignTravelPreviewResultHeaderWireSize +
	MaximumCoopCampaignTravelPreviewSectors * CoopCampaignTravelPreviewSectorWireSize;
// The planner's own codes are a short native list; anything wider is not one.
inline constexpr std::uint8_t MaximumCoopCampaignTravelPreviewPlanCode = 31;

enum class CoopCampaignTravelPreviewOutcome : std::uint8_t
{
	// The route is planned: its sectors, each leg's minutes and the total.
	Planned = 1,
	// The planner refuses this squad or destination now (no route, a busy or
	// unsupported squad, a native refusal); the plan code says why. A route
	// longer than one order may name is refused with the plan code Planned.
	// No route is filled.
	Refused = 2,
	// The authority's session or groups revision is not the request's.
	Stale = 3,
	// No strategic context to plan in (a world is loaded, no campaign yet).
	Unavailable = 4
};

struct CoopCampaignTravelPreviewRequest
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t groupsRevision = 0;
	std::uint64_t requestId = 0;
	StrategicGroupId group{};
	std::uint8_t destinationX = 0, destinationY = 0;
	// Where the asked part of a route begins, when it is not the squad's own place
	// (a route with more than one stop); 0, 0 = there.
	std::uint8_t fromX = 0, fromY = 0;
};

struct CoopCampaignTravelPreviewSector
{
	std::uint8_t x = 0, y = 0;
	std::uint32_t minutesFromPrevious = 0;
};

struct CoopCampaignTravelPreviewResult
{
	CoopCampaignTravelPreviewRequest request;
	CoopCampaignTravelPreviewOutcome outcome = CoopCampaignTravelPreviewOutcome::Unavailable;
	// The planner's own code and native error, for diagnostics only.
	std::uint8_t planCode = 0;
	std::int8_t nativeError = 0;
	// The authority's groups revision when it answered; zero only when no
	// groups record exists yet (Unavailable).
	std::uint64_t groupsRevision = 0;
	std::uint32_t totalMinutes = 0;
	std::uint8_t sectorCount = 0;
	// Origin first (no minutes), then one adjacent sector per leg. Unused
	// entries stay zero.
	std::array<CoopCampaignTravelPreviewSector, MaximumCoopCampaignTravelPreviewSectors> sectors{};
};

using CoopCampaignTravelPreviewRequestBytes = std::array<std::uint8_t, CoopCampaignTravelPreviewRequestWireSize>;
using CoopCampaignTravelPreviewResultBytes = std::array<std::uint8_t, CoopCampaignTravelPreviewResultWireSize>;

namespace TravelPreviewWire
{
inline void Put(std::uint8_t* at, std::uint64_t value, unsigned count) noexcept
{
	for (unsigned i = 0; i < count; ++i) at[i] = static_cast<std::uint8_t>(value >> (8 * i));
}
inline std::uint64_t Get(const std::uint8_t* at, unsigned count) noexcept
{
	std::uint64_t value = 0;
	for (unsigned i = 0; i < count; ++i) value |= static_cast<std::uint64_t>(at[i]) << (8 * i);
	return value;
}
// Strategic movement crosses one sector edge at a time: north, south, east or west.
inline bool Adjacent(const CoopCampaignTravelPreviewSector& a, const CoopCampaignTravelPreviewSector& b) noexcept
{
	const unsigned dx = a.x > b.x ? a.x - b.x : b.x - a.x;
	const unsigned dy = a.y > b.y ? a.y - b.y : b.y - a.y;
	return dx + dy == 1;
}
}

inline bool ValidCoopCampaignTravelPreviewRequest(const CoopCampaignTravelPreviewRequest& value) noexcept
{
	return value.sessionEpoch && value.groupsRevision && value.requestId && value.group.valid() &&
		ValidCoopCampaignSector(value.destinationX, value.destinationY) &&
		((!value.fromX && !value.fromY) || ValidCoopCampaignSector(value.fromX, value.fromY));
}

inline bool SameCoopCampaignTravelPreviewRequest(const CoopCampaignTravelPreviewRequest& a,
	const CoopCampaignTravelPreviewRequest& b) noexcept
{
	return a.sessionEpoch == b.sessionEpoch && a.groupsRevision == b.groupsRevision && a.requestId == b.requestId &&
		a.group == b.group && a.destinationX == b.destinationX && a.destinationY == b.destinationY &&
		a.fromX == b.fromX && a.fromY == b.fromY;
}

inline bool EncodeCoopCampaignTravelPreviewRequest(const CoopCampaignTravelPreviewRequest& value,
	CoopCampaignTravelPreviewRequestBytes& output) noexcept
{
	if (!ValidCoopCampaignTravelPreviewRequest(value)) return false;
	using namespace TravelPreviewWire;
	CoopCampaignTravelPreviewRequestBytes bytes{{'J', '2', 'E', 'Q'}};
	Put(bytes.data() + 4, CurrentProtocolVersion, 2);
	bytes[6] = value.fromX;
	bytes[7] = value.fromY;
	Put(bytes.data() + 8, value.sessionEpoch, 8);
	Put(bytes.data() + 16, value.groupsRevision, 8);
	Put(bytes.data() + 24, value.requestId, 8);
	bytes[32] = value.group.slot;
	Put(bytes.data() + 33, value.group.incarnation, 4);
	bytes[37] = value.destinationX;
	bytes[38] = value.destinationY;
	output = bytes;
	return true;
}

inline bool DecodeCoopCampaignTravelPreviewRequestBody(const std::uint8_t* bytes,
	CoopCampaignTravelPreviewRequest& output) noexcept
{
	using namespace TravelPreviewWire;
	// Byte 39 is reserved and stays zero.
	if (Get(bytes + 4, 2) != CurrentProtocolVersion || bytes[39]) return false;
	CoopCampaignTravelPreviewRequest value;
	value.fromX = bytes[6];
	value.fromY = bytes[7];
	value.sessionEpoch = Get(bytes + 8, 8);
	value.groupsRevision = Get(bytes + 16, 8);
	value.requestId = Get(bytes + 24, 8);
	value.group = {bytes[32], static_cast<std::uint32_t>(Get(bytes + 33, 4))};
	value.destinationX = bytes[37];
	value.destinationY = bytes[38];
	if (!ValidCoopCampaignTravelPreviewRequest(value)) return false;
	output = value;
	return true;
}

inline bool DecodeCoopCampaignTravelPreviewRequest(const std::uint8_t* bytes, std::size_t size,
	CoopCampaignTravelPreviewRequest& output) noexcept
{
	if (!bytes || size != CoopCampaignTravelPreviewRequestWireSize || bytes[0] != 'J' || bytes[1] != '2' ||
		bytes[2] != 'E' || bytes[3] != 'Q') return false;
	return DecodeCoopCampaignTravelPreviewRequestBody(bytes, output);
}

inline bool ValidCoopCampaignTravelPreviewResult(const CoopCampaignTravelPreviewResult& value) noexcept
{
	using Outcome = CoopCampaignTravelPreviewOutcome;
	if (!ValidCoopCampaignTravelPreviewRequest(value.request) || value.outcome < Outcome::Planned ||
		value.outcome > Outcome::Unavailable || value.planCode > MaximumCoopCampaignTravelPreviewPlanCode ||
		value.sectorCount > MaximumCoopCampaignTravelPreviewSectors ||
		(!value.groupsRevision && value.outcome != Outcome::Unavailable))
		return false;
	for (std::size_t i = value.sectorCount; i < value.sectors.size(); ++i)
		if (value.sectors[i].x || value.sectors[i].y || value.sectors[i].minutesFromPrevious) return false;
	if (value.outcome != Outcome::Planned)
		return !value.sectorCount && !value.totalMinutes &&
			(value.outcome != Outcome::Stale || (!value.planCode && !value.nativeError));
	// A route: the origin, then one adjacent sector per leg, each taking time,
	// never twice through a sector (the planner's own rule), ending at the
	// destination; the total is the legs' sum. Only the origin may come once
	// more: a squad on the road reaches the next sector before it can turn round.
	if (value.sectorCount < 2 || value.planCode || value.nativeError || value.sectors[0].minutesFromPrevious ||
		(value.request.fromX && (value.sectors[0].x != value.request.fromX || value.sectors[0].y != value.request.fromY)))
		return false;
	std::array<bool, 256> visited{};
	std::uint64_t total = 0;
	for (std::size_t i = 0; i < value.sectorCount; ++i)
	{
		const CoopCampaignTravelPreviewSector& sector = value.sectors[i];
		if (!ValidCoopCampaignSector(sector.x, sector.y)) return false;
		bool& seen = visited[(sector.y - 1u) * 16u + (sector.x - 1u)];
		if (seen) return false;
		seen = i != 0;
		if (i && (!TravelPreviewWire::Adjacent(value.sectors[i - 1], sector) || !sector.minutesFromPrevious))
			return false;
		total += sector.minutesFromPrevious;
	}
	const CoopCampaignTravelPreviewSector& end = value.sectors[value.sectorCount - 1];
	return total == value.totalMinutes && end.x == value.request.destinationX &&
		end.y == value.request.destinationY;
}

inline bool EncodeCoopCampaignTravelPreviewResult(const CoopCampaignTravelPreviewResult& value,
	CoopCampaignTravelPreviewResultBytes& output) noexcept
{
	if (!ValidCoopCampaignTravelPreviewResult(value)) return false;
	using namespace TravelPreviewWire;
	CoopCampaignTravelPreviewRequestBytes request;
	if (!EncodeCoopCampaignTravelPreviewRequest(value.request, request)) return false;
	CoopCampaignTravelPreviewResultBytes bytes{};
	for (std::size_t i = 0; i < request.size(); ++i) bytes[i] = request[i];
	bytes[3] = 'R';
	bytes[40] = static_cast<std::uint8_t>(value.outcome);
	bytes[41] = value.planCode;
	bytes[42] = static_cast<std::uint8_t>(value.nativeError);
	bytes[43] = value.sectorCount;
	Put(bytes.data() + 44, value.totalMinutes, 4);
	Put(bytes.data() + 48, value.groupsRevision, 8);
	for (std::size_t i = 0; i < value.sectorCount; ++i)
	{
		std::uint8_t* const at = bytes.data() + CoopCampaignTravelPreviewResultHeaderWireSize +
			i * CoopCampaignTravelPreviewSectorWireSize;
		at[0] = value.sectors[i].x;
		at[1] = value.sectors[i].y;
		Put(at + 2, value.sectors[i].minutesFromPrevious, 4);
	}
	output = bytes;
	return true;
}

inline bool DecodeCoopCampaignTravelPreviewResult(const std::uint8_t* bytes, std::size_t size,
	CoopCampaignTravelPreviewResult& output) noexcept
{
	using namespace TravelPreviewWire;
	if (!bytes || size != CoopCampaignTravelPreviewResultWireSize || bytes[0] != 'J' || bytes[1] != '2' ||
		bytes[2] != 'E' || bytes[3] != 'R' || bytes[43] > MaximumCoopCampaignTravelPreviewSectors) return false;
	CoopCampaignTravelPreviewResult value;
	if (!DecodeCoopCampaignTravelPreviewRequestBody(bytes, value.request)) return false;
	value.outcome = static_cast<CoopCampaignTravelPreviewOutcome>(bytes[40]);
	value.planCode = bytes[41];
	value.nativeError = static_cast<std::int8_t>(bytes[42]);
	value.sectorCount = bytes[43];
	value.totalMinutes = static_cast<std::uint32_t>(Get(bytes + 44, 4));
	value.groupsRevision = Get(bytes + 48, 8);
	// Every sector slot is read, so a stray byte past the route fails validation.
	for (std::size_t i = 0; i < value.sectors.size(); ++i)
	{
		const std::uint8_t* const at = bytes + CoopCampaignTravelPreviewResultHeaderWireSize +
			i * CoopCampaignTravelPreviewSectorWireSize;
		value.sectors[i] = {at[0], at[1], static_cast<std::uint32_t>(Get(at + 2, 4))};
	}
	if (!ValidCoopCampaignTravelPreviewResult(value)) return false;
	output = value;
	return true;
}
}
#endif
