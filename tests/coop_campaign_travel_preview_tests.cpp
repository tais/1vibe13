#include "CoopCampaignTravelPreview.h"
#include <cstdio>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

CoopCampaignTravelPreviewRequest Request()
{
	CoopCampaignTravelPreviewRequest value;
	value.sessionEpoch = 7; value.groupsRevision = 5; value.requestId = 41;
	value.group = {3, 0x01020304}; value.destinationX = 13; value.destinationY = 4;
	return value;
}

// A9 east to A13, then south to D13: eight sectors, seven legs.
CoopCampaignTravelPreviewResult Planned()
{
	CoopCampaignTravelPreviewResult value;
	value.request = Request();
	value.outcome = CoopCampaignTravelPreviewOutcome::Planned;
	value.groupsRevision = 5;
	const std::uint8_t xs[] = {9, 10, 11, 12, 13, 13, 13, 13}, ys[] = {1, 1, 1, 1, 1, 2, 3, 4};
	const std::uint32_t minutes[] = {0, 90, 90, 120, 90, 300, 90, 90};
	for (std::size_t i = 0; i < 8; ++i)
	{
		value.sectors[i] = {xs[i], ys[i], minutes[i]};
		value.totalMinutes += minutes[i];
	}
	value.sectorCount = 8;
	return value;
}

bool SameResult(const CoopCampaignTravelPreviewResult& a, const CoopCampaignTravelPreviewResult& b)
{
	if (!SameCoopCampaignTravelPreviewRequest(a.request, b.request) || a.outcome != b.outcome ||
		a.planCode != b.planCode || a.nativeError != b.nativeError || a.groupsRevision != b.groupsRevision ||
		a.totalMinutes != b.totalMinutes || a.sectorCount != b.sectorCount)
		return false;
	for (std::size_t i = 0; i < a.sectors.size(); ++i)
		if (a.sectors[i].x != b.sectors[i].x || a.sectors[i].y != b.sectors[i].y ||
			a.sectors[i].minutesFromPrevious != b.sectors[i].minutesFromPrevious)
			return false;
	return true;
}

void RequestCodec()
{
	const auto request = Request();
	CoopCampaignTravelPreviewRequestBytes bytes{};
	CHECK(EncodeCoopCampaignTravelPreviewRequest(request, bytes) && bytes[0] == 'J' && bytes[1] == '2' &&
		bytes[2] == 'E' && bytes[3] == 'Q' && bytes[6] == 0 && bytes[7] == 0 && bytes[8] == 7 && bytes[16] == 5 &&
		bytes[24] == 41 && bytes[32] == 3 && bytes[33] == 0x04 && bytes[36] == 0x01 && bytes[37] == 13 &&
		bytes[38] == 4 && bytes[39] == 0, "fixed little-endian request layout");
	CoopCampaignTravelPreviewRequest decoded;
	CHECK(DecodeCoopCampaignTravelPreviewRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopCampaignTravelPreviewRequest(decoded, request), "the request roundtrips exactly");
	CHECK(CoopCampaignTravelPreviewRequestWireSize == 40, "the request is 40 bytes");
	for (std::size_t size : {std::size_t(0), CoopCampaignTravelPreviewRequestWireSize - 1,
		CoopCampaignTravelPreviewRequestWireSize + 1})
		CHECK(!DecodeCoopCampaignTravelPreviewRequest(bytes.data(), size, decoded), "only the exact width decodes");
	CHECK(!DecodeCoopCampaignTravelPreviewRequest(nullptr, bytes.size(), decoded), "no bytes decode to nothing");
	for (std::size_t at : {std::size_t(0), std::size_t(2), std::size_t(3), std::size_t(4), std::size_t(6),
		std::size_t(7), std::size_t(39)})
	{
		auto bad = bytes; bad[at] ^= 0x5a;
		CHECK(!DecodeCoopCampaignTravelPreviewRequest(bad.data(), bad.size(), decoded),
			"magic, version and reserved bytes are checked");
	}
	for (std::size_t at : {std::size_t(37), std::size_t(38)})
	{
		auto off = bytes; off[at] = 17;
		CHECK(!DecodeCoopCampaignTravelPreviewRequest(off.data(), off.size(), decoded), "a destination off the map");
		off[at] = 0;
		CHECK(!DecodeCoopCampaignTravelPreviewRequest(off.data(), off.size(), decoded), "a destination of nowhere");
	}
	auto noSession = request; noSession.sessionEpoch = 0;
	CHECK(!EncodeCoopCampaignTravelPreviewRequest(noSession, bytes), "every request names its session");
	auto noRevision = request; noRevision.groupsRevision = 0;
	CHECK(!EncodeCoopCampaignTravelPreviewRequest(noRevision, bytes), "and the groups record it was plotted on");
	auto anonymous = request; anonymous.requestId = 0;
	CHECK(!EncodeCoopCampaignTravelPreviewRequest(anonymous, bytes), "every request has an id");
	auto noSlot = request; noSlot.group.slot = 0;
	CHECK(!EncodeCoopCampaignTravelPreviewRequest(noSlot, bytes), "a group has a slot");
	auto noIncarnation = request; noIncarnation.group.incarnation = 0;
	CHECK(!EncodeCoopCampaignTravelPreviewRequest(noIncarnation, bytes), "and an incarnation");
}

void PlannedCodec()
{
	const auto result = Planned();
	CHECK(ValidCoopCampaignTravelPreviewResult(result) && result.totalMinutes == 870, "a planned route is valid");
	CHECK(CoopCampaignTravelPreviewResultWireSize == 56 + 64 * 6, "the answer is 440 bytes, room for 64 sectors");
	CoopCampaignTravelPreviewResultBytes bytes{};
	CHECK(EncodeCoopCampaignTravelPreviewResult(result, bytes) && bytes[2] == 'E' && bytes[3] == 'R' &&
		bytes[37] == 13 && bytes[38] == 4 && bytes[40] == 1 && bytes[41] == 0 && bytes[42] == 0 && bytes[43] == 8 &&
		bytes[44] == (870 & 0xff) && bytes[45] == (870 >> 8) && bytes[48] == 5 && bytes[56] == 9 && bytes[57] == 1 &&
		bytes[58] == 0 && bytes[62] == 10 && bytes[63] == 1 && bytes[64] == 90 && bytes[56 + 7 * 6] == 13 &&
		bytes[56 + 7 * 6 + 1] == 4 && bytes[56 + 8 * 6] == 0, "fixed little-endian answer layout");
	CoopCampaignTravelPreviewResult decoded;
	CHECK(DecodeCoopCampaignTravelPreviewResult(bytes.data(), bytes.size(), decoded) && SameResult(decoded, result),
		"the answer roundtrips exactly");
	for (std::size_t size : {std::size_t(0), CoopCampaignTravelPreviewResultWireSize - 1,
		CoopCampaignTravelPreviewResultWireSize + 1})
		CHECK(!DecodeCoopCampaignTravelPreviewResult(bytes.data(), size, decoded), "only the exact width decodes");
	auto request = bytes; request[3] = 'Q';
	CHECK(!DecodeCoopCampaignTravelPreviewResult(request.data(), request.size(), decoded), "a request is no answer");
	auto stray = bytes; stray[56 + 8 * 6 + 2] = 1;
	CHECK(!DecodeCoopCampaignTravelPreviewResult(stray.data(), stray.size(), decoded),
		"a byte past the route fails the answer");
	auto last = bytes; last[CoopCampaignTravelPreviewResultWireSize - 1] = 1;
	CHECK(!DecodeCoopCampaignTravelPreviewResult(last.data(), last.size(), decoded), "even in the last slot");
	auto wide = bytes; wide[43] = 65;
	CHECK(!DecodeCoopCampaignTravelPreviewResult(wide.data(), wide.size(), decoded), "at most 64 sectors");
	auto outcome = bytes; outcome[40] = 0;
	CHECK(!DecodeCoopCampaignTravelPreviewResult(outcome.data(), outcome.size(), decoded), "no outcome 0");
	outcome[40] = 5;
	CHECK(!DecodeCoopCampaignTravelPreviewResult(outcome.data(), outcome.size(), decoded), "no unknown outcome");
	auto total = bytes; ++total[44];
	CHECK(!DecodeCoopCampaignTravelPreviewResult(total.data(), total.size(), decoded),
		"the total is the legs' sum on the wire too");
}

void RouteRules()
{
	auto oneSector = Planned(); oneSector.sectorCount = 1; oneSector.totalMinutes = 0;
	for (std::size_t i = 1; i < 8; ++i) oneSector.sectors[i] = {};
	CHECK(!ValidCoopCampaignTravelPreviewResult(oneSector), "a route has at least one leg");
	auto jump = Planned(); jump.sectors[3] = {12, 2, 120};
	CHECK(!ValidCoopCampaignTravelPreviewResult(jump), "each leg crosses one edge, never a corner");
	auto teleport = Planned(); teleport.sectors[5] = {13, 3, 300}; teleport.sectors[6] = {13, 2, 90};
	CHECK(!ValidCoopCampaignTravelPreviewResult(teleport), "nor skips a sector");
	// Back to A9 and on again: every leg adjacent and timed, ending at D13.
	auto back = Planned();
	const std::uint8_t backX[] = {9, 10, 9, 10, 11, 12, 13, 13, 13, 13}, backY[] = {1, 1, 1, 1, 1, 1, 1, 2, 3, 4};
	back.totalMinutes = 0;
	for (std::size_t i = 0; i < 10; ++i)
	{
		back.sectors[i] = {backX[i], backY[i], i ? 60u : 0u};
		back.totalMinutes += back.sectors[i].minutesFromPrevious;
	}
	back.sectorCount = 10;
	CHECK(!ValidCoopCampaignTravelPreviewResult(back), "never twice through a sector");
	// A squad on the road from A9 to A10 is sent back: it turns round in A10.
	auto turned = Planned();
	turned.request.destinationX = 9; turned.request.destinationY = 1;
	turned.sectors = {}; turned.sectorCount = 3;
	turned.sectors[0] = {9, 1, 0}; turned.sectors[1] = {10, 1, 25}; turned.sectors[2] = {9, 1, 90};
	turned.totalMinutes = 115;
	CoopCampaignTravelPreviewResultBytes turnedBytes{};
	CoopCampaignTravelPreviewResult turnedDecoded;
	CHECK(ValidCoopCampaignTravelPreviewResult(turned) && EncodeCoopCampaignTravelPreviewResult(turned, turnedBytes) &&
		DecodeCoopCampaignTravelPreviewResult(turnedBytes.data(), turnedBytes.size(), turnedDecoded) &&
		SameResult(turnedDecoded, turned), "a squad on the road may turn round and go home");
	auto through = turned;
	through.request.destinationX = 8; through.sectorCount = 4;
	through.sectors[3] = {8, 1, 90}; through.totalMinutes = 205;
	CHECK(ValidCoopCampaignTravelPreviewResult(through), "or back through the sector it left");
	auto circle = turned;
	circle.sectorCount = 5;
	circle.sectors[3] = {8, 1, 90}; circle.sectors[4] = {9, 1, 90}; circle.totalMinutes = 295;
	CHECK(!ValidCoopCampaignTravelPreviewResult(circle), "but not through it a third time");
	auto instant = Planned(); instant.totalMinutes -= instant.sectors[4].minutesFromPrevious;
	instant.sectors[4].minutesFromPrevious = 0;
	CHECK(!ValidCoopCampaignTravelPreviewResult(instant), "every leg takes time");
	auto origin = Planned(); origin.sectors[0].minutesFromPrevious = 5; origin.totalMinutes += 5;
	CHECK(!ValidCoopCampaignTravelPreviewResult(origin), "the origin takes none");
	auto sum = Planned(); ++sum.totalMinutes;
	CHECK(!ValidCoopCampaignTravelPreviewResult(sum), "the total is the legs' sum");
	auto elsewhere = Planned(); elsewhere.request.destinationY = 5;
	CHECK(!ValidCoopCampaignTravelPreviewResult(elsewhere), "the route ends at the asked destination");
	auto offMap = Planned(); offMap.sectors[0] = {0, 1, 0}; offMap.sectors[1] = {1, 1, 90};
	CHECK(!ValidCoopCampaignTravelPreviewResult(offMap), "every sector is on the map");
	auto coded = Planned(); coded.planCode = 8;
	CHECK(!ValidCoopCampaignTravelPreviewResult(coded), "a planned route carries no refusal code");
	auto native = Planned(); native.nativeError = 3;
	CHECK(!ValidCoopCampaignTravelPreviewResult(native), "nor a native error");
	auto unrevised = Planned(); unrevised.groupsRevision = 0;
	CHECK(!ValidCoopCampaignTravelPreviewResult(unrevised), "a planned route names the groups record");
	auto padded = Planned(); padded.sectors[20] = {1, 1, 0};
	CHECK(!ValidCoopCampaignTravelPreviewResult(padded), "unused sector slots stay zero");
}

// The next part of a route with waypoints is asked from the end of the part before.
void FromAWaypoint()
{
	auto request = Request();
	request.fromX = 9; request.fromY = 1;
	CoopCampaignTravelPreviewRequestBytes bytes{};
	CoopCampaignTravelPreviewRequest decoded;
	CHECK(EncodeCoopCampaignTravelPreviewRequest(request, bytes) && bytes[6] == 9 && bytes[7] == 1 &&
		DecodeCoopCampaignTravelPreviewRequest(bytes.data(), bytes.size(), decoded) && decoded.fromX == 9 && decoded.fromY == 1 &&
		SameCoopCampaignTravelPreviewRequest(decoded, request), "the sector it starts in goes along");
	CHECK(!SameCoopCampaignTravelPreviewRequest(request, Request()), "and makes it another question");
	for (const std::size_t at : {std::size_t(6), std::size_t(7)})
		for (const std::uint8_t value : {std::uint8_t(0), std::uint8_t(17), std::uint8_t(255)})
		{
			auto bad = bytes; bad[at] = value;
			CHECK(!DecodeCoopCampaignTravelPreviewRequest(bad.data(), bad.size(), decoded), "half a sector or one off the map is none");
		}
	auto answer = Planned();
	answer.request = request;
	CHECK(ValidCoopCampaignTravelPreviewResult(answer), "the answer starts there");
	answer.request.fromX = 10;
	CHECK(!ValidCoopCampaignTravelPreviewResult(answer), "and nowhere else");
	answer.request.fromX = answer.request.fromY = 0;
	CHECK(ValidCoopCampaignTravelPreviewResult(answer), "without one it starts where the squad is");
}

// Snakes through rows A-D: the longest route one order may name.
void LongestRoute()
{
	CoopCampaignTravelPreviewResult value;
	value.request = Request();
	value.request.destinationX = 1; value.request.destinationY = 4;
	value.outcome = CoopCampaignTravelPreviewOutcome::Planned;
	value.groupsRevision = 5;
	std::size_t count = 0;
	for (std::uint8_t y = 1; y <= 4; ++y)
		for (std::uint8_t step = 0; step < 16; ++step)
		{
			const std::uint8_t x = y % 2 ? static_cast<std::uint8_t>(1 + step) : static_cast<std::uint8_t>(16 - step);
			const std::uint32_t minutes = count ? 60 + static_cast<std::uint32_t>(count) : 0;
			value.sectors[count++] = {x, y, minutes};
			value.totalMinutes += minutes;
		}
	value.sectorCount = static_cast<std::uint8_t>(count);
	CHECK(count == MaximumCoopCampaignTravelPreviewSectors && ValidCoopCampaignTravelPreviewResult(value),
		"a 64-sector route is valid");
	CoopCampaignTravelPreviewResultBytes bytes{};
	CoopCampaignTravelPreviewResult decoded;
	CHECK(EncodeCoopCampaignTravelPreviewResult(value, bytes) &&
		DecodeCoopCampaignTravelPreviewResult(bytes.data(), bytes.size(), decoded) && SameResult(decoded, value) &&
		bytes[CoopCampaignTravelPreviewResultWireSize - 6] == 1 && bytes[CoopCampaignTravelPreviewResultWireSize - 5] == 4,
		"and fills the answer exactly");
}

void OtherOutcomes()
{
	using Outcome = CoopCampaignTravelPreviewOutcome;
	CoopCampaignTravelPreviewResult refused;
	refused.request = Request();
	refused.outcome = Outcome::Refused;
	refused.groupsRevision = 5;
	refused.planCode = 8;
	refused.nativeError = -2;
	CHECK(ValidCoopCampaignTravelPreviewResult(refused), "a refusal carries the planner's code and native error");
	CoopCampaignTravelPreviewResultBytes bytes{};
	CoopCampaignTravelPreviewResult decoded;
	CHECK(EncodeCoopCampaignTravelPreviewResult(refused, bytes) && bytes[40] == 2 && bytes[41] == 8 &&
		bytes[42] == 0xfe && DecodeCoopCampaignTravelPreviewResult(bytes.data(), bytes.size(), decoded) &&
		SameResult(decoded, refused), "and roundtrips with them");
	auto tooLong = refused; tooLong.planCode = 0; tooLong.nativeError = 0;
	CHECK(ValidCoopCampaignTravelPreviewResult(tooLong), "a route too long for one order is refused as Planned");
	auto routed = refused; routed.sectorCount = 2; routed.sectors[0] = {9, 1, 0}; routed.sectors[1] = {10, 1, 90};
	routed.totalMinutes = 90;
	CHECK(!ValidCoopCampaignTravelPreviewResult(routed), "a refusal carries no route");
	auto timed = refused; timed.totalMinutes = 90;
	CHECK(!ValidCoopCampaignTravelPreviewResult(timed), "nor minutes");
	auto wideCode = refused; wideCode.planCode = MaximumCoopCampaignTravelPreviewPlanCode + 1;
	CHECK(!ValidCoopCampaignTravelPreviewResult(wideCode), "plan codes are a short list");
	auto stale = refused; stale.outcome = Outcome::Stale; stale.planCode = 0; stale.nativeError = 0;
	stale.groupsRevision = 6;
	CHECK(ValidCoopCampaignTravelPreviewResult(stale), "a stale answer names the authority's groups record");
	auto staleCoded = stale; staleCoded.planCode = 8;
	CHECK(!ValidCoopCampaignTravelPreviewResult(staleCoded), "a stale answer planned nothing");
	auto staleUnrevised = stale; staleUnrevised.groupsRevision = 0;
	CHECK(!ValidCoopCampaignTravelPreviewResult(staleUnrevised), "and names a record");
	CoopCampaignTravelPreviewResult unavailable;
	unavailable.request = Request();
	CHECK(ValidCoopCampaignTravelPreviewResult(unavailable) && unavailable.outcome == Outcome::Unavailable,
		"before any groups record the answer is Unavailable");
	unavailable.planCode = 1;
	CHECK(ValidCoopCampaignTravelPreviewResult(unavailable), "with the planner's code when it ran");
	auto anonymous = unavailable; anonymous.request.requestId = 0;
	CHECK(!ValidCoopCampaignTravelPreviewResult(anonymous), "an answer echoes a real request");
	CHECK(!EncodeCoopCampaignTravelPreviewResult(anonymous, bytes), "and is never sent otherwise");
}
}

int main()
{
	RequestCodec();
	PlannedCodec();
	RouteRules();
	FromAWaypoint();
	LongestRoute();
	OtherOutcomes();
	if (failures) return 1;
	std::printf("coop campaign travel preview tests passed\n");
	return 0;
}
