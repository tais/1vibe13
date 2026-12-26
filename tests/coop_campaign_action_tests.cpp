#include "CoopCampaignActionAuthority.h"
#include "CoopCampaignTravelRefusal.h"
#include "CoopCampaignTime.h"
#include <cstdio>
#include <stdexcept>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
PeerIdentity Identity(unsigned n) { PeerIdentity p{}; p[0] = static_cast<std::uint8_t>(n); return p; }
CoopCampaignActionRequest Travel()
{
	CoopCampaignActionRequest request;
	request.sessionEpoch = 0x0102030405060708ull; request.controlRevision = 9; request.groupsRevision = 10; request.requestId = 11;
	request.group = {3, 0x04030201}; request.destinationX = 10; request.destinationY = 1;
	return request;
}
void Codec()
{
	auto request = Travel();
	CoopCampaignActionRequestBytes bytes{}, expected{{'J','2','A','Q',
		static_cast<std::uint8_t>(CurrentProtocolVersion),static_cast<std::uint8_t>(CurrentProtocolVersion >> 8),1,0,
		8,7,6,5,4,3,2,1, 9,0,0,0,0,0,0,0, 10,0,0,0,0,0,0,0, 11,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0, 3,10,1,0, 1,2,3,4}};
	CHECK(EncodeCoopCampaignActionRequest(request, bytes) && bytes == expected, "exact little-endian travel vector; no claimed peer identity");
	for (unsigned action = 1; action <= 10; ++action)
	{
		request = Travel(); request.action = static_cast<CoopCampaignAction>(action);
		if (action != 1) { request.group = {}; request.destinationX = request.destinationY = 0; request.decision = 0x0807060504030201ull; }
		CoopCampaignActionRequest decoded;
		CHECK(EncodeCoopCampaignActionRequest(request, bytes) && DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) &&
			SameCoopCampaignActionRequest(request, decoded), "every canonical tagged action roundtrips");
		if (action != 1) CHECK(bytes[40] == 1 && bytes[47] == 8 && !bytes[48] && !bytes[52], "arrival decision is little endian and separate from zero group identity");
		for (std::size_t size = 0; size <= bytes.size() + 1; ++size)
			if (size != bytes.size()) CHECK(!DecodeCoopCampaignActionRequest(bytes.data(), size, decoded) &&
				SameCoopCampaignActionRequest(request, decoded), "nonexact request lengths leave prior output intact");
		for (unsigned at : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 51u})
		{
			auto bad = bytes; bad[at] ^= 0xff;
			CHECK(!DecodeCoopCampaignActionRequest(bad.data(), bad.size(), decoded) && SameCoopCampaignActionRequest(request, decoded),
				"corrupt version/action/magic/reserved request bytes are transactional");
		}
		for (unsigned at : {8u, 16u, 24u, 32u})
		{
			auto bad = bytes; std::fill(bad.begin() + at, bad.begin() + at + 8, 0);
			CHECK(!DecodeCoopCampaignActionRequest(bad.data(), bad.size(), decoded), "zero epoch/revision/request id rejected");
		}
		for (unsigned outcome = 1; outcome <= 8; ++outcome)
		{
			CoopCampaignActionResult result{request, 12, 13, static_cast<CoopCampaignActionOutcome>(outcome), 0}, out;
			CoopCampaignActionResultBytes encoded;
			CHECK(EncodeCoopCampaignActionResult(result, encoded) && encoded[3] == 'R' && encoded[7] == outcome && encoded[56] == 12 &&
				encoded[64] == 13 && DecodeCoopCampaignActionResult(encoded.data(), encoded.size(), out) &&
				SameCoopCampaignActionRequest(request, out.request) && out.controlRevision == 12 && out.groupsRevision == 13 &&
				out.outcome == result.outcome && !out.nativeDetail, "every terminal result roundtrips its exact request and revisions");
			for (std::size_t size = 0; size <= encoded.size() + 1; ++size)
				if (size != encoded.size()) CHECK(!DecodeCoopCampaignActionResult(encoded.data(), size, out) &&
					SameCoopCampaignActionRequest(request, out.request) && out.outcome == result.outcome, "nonexact result lengths are transactional");
			for (unsigned at : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 51u, 74u, 75u, 76u, 77u, 78u, 79u})
			{
				auto bad = encoded; bad[at] ^= 0xff;
				CHECK(!DecodeCoopCampaignActionResult(bad.data(), bad.size(), out) && out.outcome == result.outcome,
					"invalid result header and reserved bytes leave terminal output intact");
			}
		}
	}
	request = Travel();
	for (unsigned fault = 0; fault < 7; ++fault)
	{
		auto bad = request;
		if (fault == 0) bad.decision = 1;
		if (fault == 1) bad.group.slot = 0;
		if (fault == 2) bad.group.incarnation = 0;
		if (fault == 3) bad.destinationX = 0;
		if (fault == 4) bad.destinationX = 17;
		if (fault == 5) bad.destinationY = 0;
		if (fault == 6) bad.destinationY = 17;
		auto saved = bytes;
		CHECK(!EncodeCoopCampaignActionRequest(bad, bytes) && bytes == saved, "invalid travel payload cannot replace output");
	}
	request.action = CoopCampaignAction::StopArrival; request.decision = 1; request.group = {}; request.destinationX = request.destinationY = 0;
	CHECK(EncodeCoopCampaignActionRequest(request, bytes), "canonical arrival fixture");
	for (unsigned at : {48u, 49u, 50u, 52u, 53u, 54u, 55u})
	{
		auto bad = bytes; bad[at] = 1; CoopCampaignActionRequest decoded;
		CHECK(!DecodeCoopCampaignActionRequest(bad.data(), bad.size(), decoded), "unused arrival group/destination bytes must all be zero");
	}
	request.decision = 0;
	CHECK(!EncodeCoopCampaignActionRequest(request, bytes), "arrival decision cannot be zero");
	CHECK(!DecodeCoopCampaignActionRequest(nullptr, 56, request), "null request rejected");
	CoopCampaignActionResult result{Travel(), 9, 10, CoopCampaignActionOutcome::Applied, 0}, decoded;
	CoopCampaignActionResultBytes encoded{}; encoded.fill(0xee); const auto saved = encoded;
	CHECK(!EncodeCoopCampaignActionResult(result, encoded) && encoded == saved, "applied receipt requires consumed control barrier");
	result.outcome = CoopCampaignActionOutcome::NativeRejected;
	CHECK(!EncodeCoopCampaignActionResult(result, encoded), "native rejection also requires consumed control barrier");
	result.controlRevision = 10; result.nativeDetail = 0x0102;
	CHECK(EncodeCoopCampaignActionResult(result, encoded) && encoded[72] == 2 && encoded[73] == 1 &&
		DecodeCoopCampaignActionResult(encoded.data(), encoded.size(), decoded) && decoded.nativeDetail == 0x0102, "captured native detail has explicit width/endianness");
	result.outcome = CoopCampaignActionOutcome::Stale;
	CHECK(!EncodeCoopCampaignActionResult(result, encoded), "preflight rejection cannot claim native execution detail");
	CHECK(!DecodeCoopCampaignActionResult(nullptr, 80, decoded), "null result rejected");
}
struct Fixture
{
	PeerIdentity identities[2]{Identity(1), Identity(2)};
	CoopCampaignActionAuthority::Peer peers[2]{{identities[0], TransportPeer{1}}, {identities[1], TransportPeer{2}}};
	CoopCampaignStatusLedger status;
	CoopCampaignGroups groups;
	CoopCampaignActionAuthority authority;
	Fixture()
	{
		CoopCampaignStatus clock; clock.phase = CoopCampaignPhase::Strategic;
		CHECK(status.beginSession(1) && status.observe(clock, identities, 2) && authority.reconcile(peers, 2), "two ready authenticated peers");
		groups.sessionEpoch = 1; groups.revision = 1; groups.available = true; groups.groupCount = groups.memberCount = 1;
		groups.groups[0].id = {3, 4}; groups.groups[0].x = 9; groups.groups[0].y = 1; groups.groups[0].memberCount = 1;
		groups.members[0].actor = {1, 1};
		CHECK(ValidCoopCampaignGroups(groups), "native group observation fixture");
	}
	CoopCampaignActionRequest request(std::uint64_t id = 1) const
	{
		auto r = Travel(); r.sessionEpoch = 1; r.controlRevision = status.value().timeControlRevision; r.groupsRevision = groups.revision;
		r.requestId = id; r.group = groups.groups[0].id;
		return r;
	}
	CoopCampaignActionRequest arrival(CoopCampaignAction action, std::uint64_t id = 1) const
	{
		auto r = request(id); r.action = action; r.decision = status.value().arrival.decision;
		r.group = {}; r.destinationX = r.destinationY = 0;
		return r;
	}
	void observeArrival(CoopCampaignArrival value)
	{
		auto clock = status.value(); clock.arrival = value;
		CHECK(status.observe(clock, identities, 2), "observe native arrival");
	}
};
void PolicyAndState()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, true);
	};
	CHECK(allowed(f.request()) == CoopCampaignActionOutcome::Applied, "shared campaign authority is independent of time leadership");
	CHECK(ValidateCoopCampaignActionRequest(f.request(), f.status.value(), f.groups, f.identities[0], false, true, true) == CoopCampaignActionOutcome::NotReady &&
		ValidateCoopCampaignActionRequest(f.request(), f.status.value(), f.groups, f.identities[0], true, false, true) == CoopCampaignActionOutcome::Unauthorized &&
		ValidateCoopCampaignActionRequest(f.request(), f.status.value(), f.groups, f.identities[0], true, true, false) == CoopCampaignActionOutcome::Unavailable &&
		ValidateCoopCampaignActionRequest(f.request(), f.status.value(), f.groups, PeerIdentity{}, true, true, true) == CoopCampaignActionOutcome::NotReady,
		"readiness, explicit policy, native context and authenticated identity are separate gates");
	for (unsigned fault = 0; fault < 5; ++fault)
	{
		auto r = f.request();
		if (fault == 0) ++r.sessionEpoch;
		if (fault == 1) ++r.controlRevision;
		if (fault == 2) ++r.groupsRevision;
		if (fault == 3) ++r.group.incarnation;
		if (fault == 4) ++r.group.slot;
		CHECK(allowed(r) == CoopCampaignActionOutcome::Stale, "epoch/control/groups/exact group identity must match server observation");
	}
	// Another squad's step and the other player's order came in between.
	const auto seen = f.request();
	++f.groups.revision;
	CHECK(f.status.consumeTimeControlRevision(f.status.value().timeControlRevision) && allowed(seen) == CoopCampaignActionOutcome::Applied,
		"an order for a squad that still stands there is not refused for what happened elsewhere");
	for (unsigned action = 1; action <= 29; ++action)
		CHECK(CoopCampaignActionTakesAnOlderPicture(static_cast<CoopCampaignAction>(action)) ==
			(action == 1 || (action >= 11 && action <= 14) || (action >= 20 && action <= 23) || action == 29),
			"what can be paid or answered twice needs the current picture");
	auto r = f.request(); r.destinationX = 11;
	CHECK(allowed(r) == CoopCampaignActionOutcome::Applied, "a multi-leg destination is planned by the server");
	r.destinationX = 10; r.destinationY = 2;
	CHECK(allowed(r) == CoopCampaignActionOutcome::Applied, "a diagonal destination is reached by a native orthogonal route");
	r.destinationX = f.groups.groups[0].x; r.destinationY = f.groups.groups[0].y;
	CHECK(allowed(r) == CoopCampaignActionOutcome::Unsupported, "the group's own sector is no destination");
	f.groups.groups[0].vehicle = true;
	CHECK(allowed(f.request()) == CoopCampaignActionOutcome::Unsupported, "vehicles await native travel implementation");
	f.groups.groups[0].vehicle = false; f.groups.groups[0].betweenSectors = true; f.groups.groups[0].nextX = 10; f.groups.groups[0].nextY = 1;
	auto onward = f.request();
	CHECK(allowed(onward) == CoopCampaignActionOutcome::Applied, "a squad on the road takes a new way from the next sector");
	onward.destinationX = f.groups.groups[0].x; onward.destinationY = f.groups.groups[0].y;
	CHECK(allowed(onward) == CoopCampaignActionOutcome::Applied, "or back to where it came from");
	--onward.groupsRevision;
	CHECK(allowed(onward) == CoopCampaignActionOutcome::Unavailable, "but only from a player who saw it leave");
	f.groups.groups[0].betweenSectors = false; f.groups.groups[0].nextX = f.groups.groups[0].nextY = 0;
	CoopCampaignArrival npc; npc.decision = 1; npc.kind = CoopCampaignArrivalKind::WildernessNpc;
	npc.stage = CoopCampaignArrivalStage::Pending; npc.x = 10; npc.y = 1; npc.pendingCount = 1;
	f.observeArrival(npc);
	CHECK(allowed(f.request()) == CoopCampaignActionOutcome::Unavailable, "travel cannot bypass an arrival decision");
	CHECK(allowed(f.arrival(CoopCampaignAction::AcknowledgeArrival)) == CoopCampaignActionOutcome::Applied &&
		allowed(f.arrival(CoopCampaignAction::StopArrival)) == CoopCampaignActionOutcome::Applied,
		"on the way, stock's box offers Continue and Stop (S4c)");
	npc.decision = 2; npc.finalDestination = true; f.observeArrival(npc);
	CHECK(allowed(f.arrival(CoopCampaignAction::AcknowledgeArrival)) == CoopCampaignActionOutcome::Applied &&
		allowed(f.arrival(CoopCampaignAction::StopArrival)) == CoopCampaignActionOutcome::Unsupported,
		"where the route ends, stock's box offers only OK");
	r = f.arrival(CoopCampaignAction::StopArrival); --r.decision;
	CHECK(allowed(r) == CoopCampaignActionOutcome::Stale, "older decision cannot answer its replacement");
	CoopCampaignArrival battle; battle.decision = 3; battle.kind = CoopCampaignArrivalKind::Battle;
	battle.stage = CoopCampaignArrivalStage::Prepared; battle.x = 10; battle.y = 1; battle.pendingCount = 1;
	battle.involvedMercs = 1; battle.nativeEnterSector = battle.nativeRetreat = true; f.observeArrival(battle);
	CHECK(allowed(f.arrival(CoopCampaignAction::EnterArrivalForced)) == CoopCampaignActionOutcome::Applied &&
		allowed(f.arrival(CoopCampaignAction::EnterArrivalSpread)) == CoopCampaignActionOutcome::Unsupported &&
		allowed(f.arrival(CoopCampaignAction::RetreatArrival)) == CoopCampaignActionOutcome::Applied &&
		allowed(f.arrival(CoopCampaignAction::StopArrival)) == CoopCampaignActionOutcome::Unsupported, "exact prepared native action capabilities");
	battle.nativePlacement = true; battle.nativeRetreat = false; f.observeArrival(battle);
	CHECK(allowed(f.arrival(CoopCampaignAction::EnterArrivalForced)) == CoopCampaignActionOutcome::Unsupported &&
		allowed(f.arrival(CoopCampaignAction::EnterArrivalSpread)) == CoopCampaignActionOutcome::Applied &&
		allowed(f.arrival(CoopCampaignAction::RetreatArrival)) == CoopCampaignActionOutcome::Unsupported, "deployment and retreat follow native capability flags");
	battle.pendingCount = 2; f.observeArrival(battle);
	CHECK(allowed(f.arrival(CoopCampaignAction::EnterArrivalSpread)) == CoopCampaignActionOutcome::Unavailable, "multiple pending decisions block battle entry");
	battle.pendingCount = 1; f.observeArrival(battle);
	f.groups.available = false; f.groups.groupCount = f.groups.memberCount = 0;
	CHECK(allowed(f.arrival(CoopCampaignAction::EnterArrivalSpread)) == CoopCampaignActionOutcome::Applied, "exact arrival can resolve while group observation is explicitly unavailable");
	CHECK(allowed(f.arrival(CoopCampaignAction::AcceptReinforcements)) == CoopCampaignActionOutcome::Unsupported &&
		allowed(f.arrival(CoopCampaignAction::DeclineReinforcements)) == CoopCampaignActionOutcome::Unsupported,
		"a prepared battle asks no reinforcement question");
	CoopCampaignArrival asking; asking.decision = 4; asking.kind = CoopCampaignArrivalKind::Battle;
	asking.stage = CoopCampaignArrivalStage::ReinforcementsRequired; asking.x = 10; asking.y = 1; asking.pendingCount = 1;
	f.observeArrival(asking);
	auto accept = f.arrival(CoopCampaignAction::AcceptReinforcements);
	auto decline = f.arrival(CoopCampaignAction::DeclineReinforcements);
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(accept, bytes) && bytes[6] == 18 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, accept) &&
		EncodeCoopCampaignActionRequest(decline, bytes) && bytes[6] == 19, "reinforcement answers are kinds 18 and 19");
	CHECK(allowed(accept) == CoopCampaignActionOutcome::Applied && allowed(decline) == CoopCampaignActionOutcome::Applied,
		"either answer is open while the battle asks for militia");
	CHECK(allowed(f.arrival(CoopCampaignAction::EnterArrivalForced)) == CoopCampaignActionOutcome::Unsupported,
		"no battle entry before the reinforcement question is answered");
	auto stale = accept; --stale.decision;
	auto grouped = accept; grouped.group = f.groups.groups[0].id;
	auto noDecision = accept; noDecision.decision = 0;
	CHECK(allowed(stale) == CoopCampaignActionOutcome::Stale && !ValidCoopCampaignActionRequest(grouped) &&
		!ValidCoopCampaignActionRequest(noDecision), "an answer names exactly the asking battle and nothing else");
	CHECK(allowed(f.arrival(CoopCampaignAction::AcceptCoordination)) == CoopCampaignActionOutcome::Unsupported &&
		allowed(f.arrival(CoopCampaignAction::DeclineCoordination)) == CoopCampaignActionOutcome::Unsupported,
		"a battle asks no coordination question");
}
// Stock's "coordinate a simultaneous arrival?" (wall 2): its two answers, only
// for the exact pending question.
void CoordinationQuestion()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, true);
	};
	CHECK(allowed(f.arrival(CoopCampaignAction::AcceptCoordination)) != CoopCampaignActionOutcome::Applied, "nothing to coordinate yet");
	CoopCampaignArrival question; question.decision = 5; question.kind = CoopCampaignArrivalKind::CoordinateAttack;
	question.stage = CoopCampaignArrivalStage::Pending; question.x = 10; question.y = 1; question.pendingCount = 1;
	f.observeArrival(question);
	auto together = f.arrival(CoopCampaignAction::AcceptCoordination), alone = f.arrival(CoopCampaignAction::DeclineCoordination);
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(together, bytes) && bytes[6] == 24 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, together) &&
		EncodeCoopCampaignActionRequest(alone, bytes) && bytes[6] == 25, "the two answers are kinds 24 and 25");
	bytes[6] = 30;
	CHECK(!DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded), "kind 28 is the last one");
	CHECK(allowed(together) == CoopCampaignActionOutcome::Applied && allowed(alone) == CoopCampaignActionOutcome::Applied,
		"any ready player may give either answer");
	for (const auto action : {CoopCampaignAction::AcknowledgeArrival, CoopCampaignAction::StopArrival, CoopCampaignAction::EnterArrivalForced,
		CoopCampaignAction::RetreatArrival, CoopCampaignAction::AcceptReinforcements, CoopCampaignAction::DeclineReinforcements})
		CHECK(allowed(f.arrival(action)) == CoopCampaignActionOutcome::Unsupported, "no other choice answers it");
	CHECK(allowed(f.request()) == CoopCampaignActionOutcome::Unavailable, "no new travel while it waits");
	auto old = together; --old.decision;
	auto grouped = together; grouped.group = f.groups.groups[0].id;
	auto placed = alone; placed.destinationX = 1;
	auto unnamed = alone; unnamed.decision = 0;
	CHECK(allowed(old) == CoopCampaignActionOutcome::Stale && !ValidCoopCampaignActionRequest(grouped) &&
		!ValidCoopCampaignActionRequest(placed) && !ValidCoopCampaignActionRequest(unnamed), "an answer names exactly the question");
	question.pendingCount = 2; f.observeArrival(question);
	CHECK(allowed(f.arrival(CoopCampaignAction::AcceptCoordination)) == CoopCampaignActionOutcome::Applied, "another arrival waiting does not hold the answer");
	question.stage = CoopCampaignArrivalStage::Failed; question.decision = 6; f.observeArrival(question);
	CHECK(allowed(f.arrival(CoopCampaignAction::AcceptCoordination)) == CoopCampaignActionOutcome::Failed, "a failed decision takes no answer");
}
void HandOverInALoadedSector()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, false);
	};
	auto give = f.arrival(CoopCampaignAction::HandOverMerc); give.decision = 3u | (std::uint64_t(4) << 16);
	CoopCampaignActionRequestBytes bytes{};
	CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(give, bytes) && bytes[6] == 20 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, give),
		"a hand-over is kind 20 and roundtrips");
	auto grouped = give; grouped.group = f.groups.groups[0].id;
	auto noMerc = give; noMerc.decision = 0;
	auto extra = give; extra.destinationX = 1;
	CHECK(!ValidCoopCampaignActionRequest(grouped) && !ValidCoopCampaignActionRequest(noMerc) &&
		!ValidCoopCampaignActionRequest(extra), "a hand-over names exactly one merc");
	CHECK(allowed(give) == CoopCampaignActionOutcome::Unavailable, "there is nobody to hand over on the map");
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical;
	CHECK(f.status.observe(clock, f.identities, 2), "observe a loaded battle");
	give.controlRevision = f.status.value().timeControlRevision;
	CHECK(allowed(give) == CoopCampaignActionOutcome::Applied, "in battle or at peace, the server then checks control");
	clock = f.status.value(); clock.surrenderOffer = 4;
	CHECK(f.status.observe(clock, f.identities, 2), "observe a surrender offer");
	give.controlRevision = f.status.value().timeControlRevision;
	CHECK(allowed(give) == CoopCampaignActionOutcome::Unavailable, "a pending surrender decision blocks it");
}

void ReturnToMapFromSecuredSector()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, false);
	};
	const auto returnRequest = [&](std::uint64_t decision) {
		auto r = f.arrival(CoopCampaignAction::ReturnToMap); r.decision = decision;
		return r;
	};
	CoopCampaignActionRequestBytes bytes{};
	CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(returnRequest(7), bytes) && bytes[6] == 11 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopCampaignActionRequest(decoded, returnRequest(7)), "return-to-map is kind 11 and roundtrips");
	auto travelShaped = returnRequest(7); travelShaped.group = f.groups.groups[0].id;
	CHECK(!ValidCoopCampaignActionRequest(returnRequest(0)) && !ValidCoopCampaignActionRequest(travelShaped),
		"return-to-map carries only an exact secured-sector token");
	CHECK(allowed(returnRequest(1)) == CoopCampaignActionOutcome::Unavailable,
		"strategic play has no secured sector to leave");
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical;
	CHECK(f.status.observe(clock, f.identities, 2), "observe ordinary tactical encounter");
	CHECK(allowed(returnRequest(1)) == CoopCampaignActionOutcome::Unavailable,
		"an unsecured encounter cannot be abandoned through return-to-map");
	clock = f.status.value(); clock.securedSector = 5;
	CHECK(f.status.observe(clock, f.identities, 2), "observe secured sector");
	CHECK(allowed(returnRequest(5)) == CoopCampaignActionOutcome::Applied,
		"any ready player may return from a secured sector, independent of time leadership");
	CHECK(allowed(returnRequest(4)) == CoopCampaignActionOutcome::Stale, "an older secured-sector token is stale");
	auto old = returnRequest(5); --old.controlRevision;
	CHECK(allowed(old) == CoopCampaignActionOutcome::Applied, "the return is about the sector, whatever else changed");
	++old.controlRevision; ++old.controlRevision;
	CHECK(allowed(old) == CoopCampaignActionOutcome::Stale, "a revision the server never had is refused");
	clock = f.status.value(); clock.surrenderOffer = 3;
	CHECK(f.status.observe(clock, f.identities, 2) && allowed(returnRequest(5)) == CoopCampaignActionOutcome::Unavailable,
		"a pending surrender offer keeps the sector open");
	CHECK(ValidateCoopCampaignActionRequest(returnRequest(5), f.status.value(), f.groups, f.identities[1], false, true, false) ==
			CoopCampaignActionOutcome::NotReady &&
		ValidateCoopCampaignActionRequest(returnRequest(5), f.status.value(), f.groups, f.identities[1], true, false, false) ==
			CoopCampaignActionOutcome::Unauthorized, "readiness and explicit policy still gate the return");
}
void EnterSectorForPeacefulPlay()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, true);
	};
	auto enter = f.request(); enter.action = CoopCampaignAction::EnterSector;
	enter.destinationX = f.groups.groups[0].x; enter.destinationY = f.groups.groups[0].y;
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(enter, bytes) && bytes[6] == 12 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, enter),
		"enter-sector is kind 12 and roundtrips with its exact group and displayed sector");
	auto withDecision = enter; withDecision.decision = 1;
	auto withoutGroup = enter; withoutGroup.group = {};
	CHECK(!ValidCoopCampaignActionRequest(withDecision) && !ValidCoopCampaignActionRequest(withoutGroup),
		"enter-sector names a group and its sector, never a decision token");
	CHECK(allowed(enter) == CoopCampaignActionOutcome::Applied, "any ready player may enter a group's own sector");
	auto elsewhere = enter; elsewhere.destinationX = 10;
	CHECK(allowed(elsewhere) == CoopCampaignActionOutcome::Stale, "the displayed sector must be the group's current sector");
	CHECK(ValidateCoopCampaignActionRequest(enter, f.status.value(), f.groups, f.identities[1], true, true, false) ==
		CoopCampaignActionOutcome::Unavailable, "a loaded tactical world blocks peaceful entry");
	f.groups.groups[0].z = 1;
	CHECK(allowed(enter) == CoopCampaignActionOutcome::Applied, "an underground level may be entered peacefully");
	f.groups.groups[0].z = 0; f.groups.groups[0].vehicle = true;
	CHECK(allowed(enter) == CoopCampaignActionOutcome::Unsupported, "vehicle groups await native vehicle support");
	f.groups.groups[0].vehicle = false; f.groups.groups[0].betweenSectors = true;
	f.groups.groups[0].nextX = 10; f.groups.groups[0].nextY = 1;
	CHECK(allowed(enter) == CoopCampaignActionOutcome::Unavailable, "a travelling group cannot enter a sector");
	f.groups.groups[0].betweenSectors = false; f.groups.groups[0].nextX = f.groups.groups[0].nextY = 0;
	CoopCampaignArrival npc; npc.decision = 1; npc.kind = CoopCampaignArrivalKind::WildernessNpc;
	npc.stage = CoopCampaignArrivalStage::Pending; npc.x = 10; npc.y = 1; npc.pendingCount = 1;
	f.observeArrival(npc);
	enter.controlRevision = f.status.value().timeControlRevision;
	CHECK(allowed(enter) == CoopCampaignActionOutcome::Unavailable, "a pending arrival decision comes first");
}

void TakeExitGridFromSecuredSector()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, false);
	};
	const auto exitRequest = [&](std::uint64_t decision) {
		auto r = f.arrival(CoopCampaignAction::TakeExitGrid); r.decision = decision; r.group = f.groups.groups[0].id;
		return r;
	};
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(exitRequest(5), bytes) && bytes[6] == 13 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, exitRequest(5)),
		"take-exit-grid is kind 13 and roundtrips the secured sector and exact group");
	auto noGroup = exitRequest(5); noGroup.group = {};
	auto withDestination = exitRequest(5); withDestination.destinationX = 9;
	CHECK(!ValidCoopCampaignActionRequest(noGroup) && !ValidCoopCampaignActionRequest(exitRequest(0)) &&
		!ValidCoopCampaignActionRequest(withDestination), "exit-grid requests carry only a sector token and a group");
	CHECK(allowed(exitRequest(5)) == CoopCampaignActionOutcome::Unavailable, "strategic play has no exit grid to take");
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical; clock.securedSector = 5;
	CHECK(f.status.observe(clock, f.identities, 2), "observe secured sector");
	CHECK(allowed(exitRequest(5)) == CoopCampaignActionOutcome::Applied, "any ready player may take a secured exit grid");
	CHECK(allowed(exitRequest(4)) == CoopCampaignActionOutcome::Stale, "older secured sector is stale");
	auto otherGroup = exitRequest(5); otherGroup.group = {9, 9};
	CHECK(allowed(otherGroup) == CoopCampaignActionOutcome::Stale, "unknown group is stale");
	f.groups.groups[0].vehicle = true;
	CHECK(allowed(exitRequest(5)) == CoopCampaignActionOutcome::Unsupported, "vehicle groups cannot take exit grids");
	f.groups.groups[0].vehicle = false; f.groups.available = false; f.groups.groupCount = f.groups.memberCount = 0;
	CHECK(allowed(exitRequest(5)) == CoopCampaignActionOutcome::Unavailable, "exit grids need a group observation");
}

// 1.3: stock's map-edge exit names the exact group, the exact secured sector
// and the surface sector across one edge of the group's own.
void ExitSectorFromSecuredSector()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, false);
	};
	const auto edgeRequest = [&](std::uint64_t decision, std::uint8_t x, std::uint8_t y) {
		auto r = f.arrival(CoopCampaignAction::ExitSector); r.decision = decision; r.group = f.groups.groups[0].id;
		r.destinationX = x; r.destinationY = y;
		return r;
	};
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(edgeRequest(5, 10, 1), bytes) && bytes[6] == 21 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, edgeRequest(5, 10, 1)),
		"exit-sector is kind 21 and roundtrips the secured sector, the exact group and the sector across the edge");
	auto noGroup = edgeRequest(5, 10, 1); noGroup.group = {};
	CHECK(!ValidCoopCampaignActionRequest(noGroup) && !ValidCoopCampaignActionRequest(edgeRequest(0, 10, 1)) &&
		!ValidCoopCampaignActionRequest(edgeRequest(5, 0, 1)) && !ValidCoopCampaignActionRequest(edgeRequest(5, 10, 17)),
		"a map-edge exit needs a sector token, a group and a valid destination");
	CHECK(allowed(edgeRequest(5, 10, 1)) == CoopCampaignActionOutcome::Unavailable, "strategic play has no map edge to cross");
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical; clock.securedSector = 5;
	CHECK(f.status.observe(clock, f.identities, 2), "observe secured sector");
	CHECK(allowed(edgeRequest(5, 10, 1)) == CoopCampaignActionOutcome::Applied &&
		allowed(edgeRequest(5, 8, 1)) == CoopCampaignActionOutcome::Applied &&
		allowed(edgeRequest(5, 9, 2)) == CoopCampaignActionOutcome::Applied,
		"any ready player may leave across the east, west or south edge of the group's sector");
	CHECK(allowed(edgeRequest(5, 11, 1)) == CoopCampaignActionOutcome::Stale &&
		allowed(edgeRequest(5, 10, 2)) == CoopCampaignActionOutcome::Stale &&
		allowed(edgeRequest(5, 9, 1)) == CoopCampaignActionOutcome::Stale,
		"a sector two edges away, a diagonal one or the group's own is not across one edge");
	CHECK(allowed(edgeRequest(4, 10, 1)) == CoopCampaignActionOutcome::Stale, "older secured sector is stale");
	f.groups.groups[0].z = 1;
	CHECK(allowed(edgeRequest(5, 10, 1)) == CoopCampaignActionOutcome::Applied, "an underground edge leads to the next sector on that level");
	f.groups.groups[0].z = 0; f.groups.groups[0].vehicle = true;
	CHECK(allowed(edgeRequest(5, 10, 1)) == CoopCampaignActionOutcome::Unsupported, "vehicle groups cannot cross a map edge");
	f.groups.groups[0].vehicle = false; f.groups.available = false; f.groups.groupCount = f.groups.memberCount = 0;
	CHECK(allowed(edgeRequest(5, 10, 1)) == CoopCampaignActionOutcome::Unavailable, "map edges need a group observation");
}

// Stock's exit arrows during a battle: the exact group, the exact battle (its
// world generation) and the surface sector across one edge.
void RetreatFromABattle()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, false);
	};
	const auto retreat = [&](std::uint64_t battle, std::uint8_t x, std::uint8_t y) {
		auto r = f.arrival(CoopCampaignAction::RetreatFromSector); r.decision = battle; r.group = f.groups.groups[0].id;
		r.destinationX = x; r.destinationY = y;
		return r;
	};
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(retreat(77, 10, 1), bytes) && bytes[6] == 29 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, retreat(77, 10, 1)),
		"a retreat is kind 29 and roundtrips the battle, the exact group and the sector across the edge");
	auto noGroup = retreat(77, 10, 1); noGroup.group = {};
	CHECK(!ValidCoopCampaignActionRequest(noGroup) && !ValidCoopCampaignActionRequest(retreat(0, 10, 1)) &&
		!ValidCoopCampaignActionRequest(retreat(77, 0, 1)) && !ValidCoopCampaignActionRequest(retreat(77, 10, 17)),
		"a retreat needs a battle, a group and a valid destination");
	CHECK(allowed(retreat(77, 10, 1)) == CoopCampaignActionOutcome::Unavailable, "nobody retreats on the map");
	auto battle = f.status.value(); battle.phase = CoopCampaignPhase::Tactical;
	CHECK(f.status.observe(battle, f.identities, 2), "observe a battle");
	CHECK(allowed(retreat(77, 10, 1)) == CoopCampaignActionOutcome::Applied &&
		allowed(retreat(77, 8, 1)) == CoopCampaignActionOutcome::Applied &&
		allowed(retreat(77, 9, 2)) == CoopCampaignActionOutcome::Applied, "any ready player may take the squad out of a battle");
	CHECK(allowed(retreat(77, 11, 1)) == CoopCampaignActionOutcome::Stale &&
		allowed(retreat(77, 10, 2)) == CoopCampaignActionOutcome::Stale &&
		allowed(retreat(77, 9, 1)) == CoopCampaignActionOutcome::Stale, "only across one edge");
	auto leave = f.arrival(CoopCampaignAction::ExitSector); leave.decision = 5; leave.group = f.groups.groups[0].id;
	leave.destinationX = 10; leave.destinationY = 1;
	CHECK(allowed(leave) == CoopCampaignActionOutcome::Unavailable, "the peaceful exit is not one from a battle");
	f.groups.groups[0].z = 1;
	CHECK(allowed(retreat(77, 10, 1)) == CoopCampaignActionOutcome::Unsupported, "a battle underground is not left over an edge yet");
	f.groups.groups[0].z = 0; f.groups.groups[0].vehicle = true;
	CHECK(allowed(retreat(77, 10, 1)) == CoopCampaignActionOutcome::Unsupported, "vehicle groups cannot cross a map edge");
	const auto standing = f.groups.groups[0];
	f.groups.groups[0].vehicle = false; f.groups.groups[0].betweenSectors = true;
	f.groups.groups[0].nextX = 10; f.groups.groups[0].nextY = 1;
	CHECK(allowed(retreat(77, 10, 1)) == CoopCampaignActionOutcome::Unavailable, "a squad on the road is gone already");
	f.groups.groups[0] = standing; f.groups.groups[0].vehicle = false;
	battle = f.status.value(); battle.securedSector = 5;
	CHECK(f.status.observe(battle, f.identities, 2), "observe the won sector");
	leave = f.arrival(CoopCampaignAction::ExitSector); leave.decision = 5; leave.group = f.groups.groups[0].id;
	leave.destinationX = 10; leave.destinationY = 1;
	CHECK(allowed(retreat(77, 10, 1)) == CoopCampaignActionOutcome::Unavailable && allowed(leave) == CoopCampaignActionOutcome::Applied,
		"after the battle the squad leaves the peaceful way");
}

// 5.6: stock auto-bandage in the exact secured sector, started when it is not
// running and stopped while it runs.
void AutoBandageInSecuredSector()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, false);
	};
	const auto bandage = [&](CoopCampaignAction action, std::uint64_t decision) {
		auto r = f.arrival(action); r.decision = decision; return r;
	};
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(bandage(CoopCampaignAction::AutoBandage, 5), bytes) && bytes[6] == 22 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopCampaignActionRequest(decoded, bandage(CoopCampaignAction::AutoBandage, 5)) &&
		EncodeCoopCampaignActionRequest(bandage(CoopCampaignAction::StopAutoBandage, 5), bytes) && bytes[6] == 23,
		"auto-bandage is kind 22 and its stop kind 23, both carrying only the secured sector");
	auto withGroup = bandage(CoopCampaignAction::AutoBandage, 5); withGroup.group = f.groups.groups[0].id;
	auto withDestination = bandage(CoopCampaignAction::StopAutoBandage, 5); withDestination.destinationX = 9;
	CHECK(!ValidCoopCampaignActionRequest(bandage(CoopCampaignAction::AutoBandage, 0)) &&
		!ValidCoopCampaignActionRequest(withGroup) && !ValidCoopCampaignActionRequest(withDestination),
		"an auto-bandage request names the sector token and nothing else");
	CHECK(allowed(bandage(CoopCampaignAction::AutoBandage, 5)) == CoopCampaignActionOutcome::Unavailable,
		"strategic play has nobody to bandage in a sector");
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical; clock.securedSector = 5;
	CHECK(f.status.observe(clock, f.identities, 2), "observe secured sector");
	CHECK(allowed(bandage(CoopCampaignAction::AutoBandage, 5)) == CoopCampaignActionOutcome::Applied &&
		allowed(bandage(CoopCampaignAction::StopAutoBandage, 5)) == CoopCampaignActionOutcome::Unavailable,
		"any ready player may start it in the secured sector; there is nothing to stop yet");
	CHECK(allowed(bandage(CoopCampaignAction::AutoBandage, 4)) == CoopCampaignActionOutcome::Stale, "an older secured sector is stale");
	clock = f.status.value(); clock.autoBandage = true;
	CHECK(f.status.observe(clock, f.identities, 2), "observe auto-bandage running");
	CHECK(allowed(bandage(CoopCampaignAction::StopAutoBandage, 5)) == CoopCampaignActionOutcome::Applied &&
		allowed(bandage(CoopCampaignAction::AutoBandage, 5)) == CoopCampaignActionOutcome::Unavailable,
		"while it runs any ready player may stop it and nobody can start it again");
}

void SetAssignmentOnTheMap()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r, bool strategic = true) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, strategic);
	};
	auto assign = f.request(); assign.action = CoopCampaignAction::SetAssignment; assign.group = {};
	assign.decision = 0x0003u | (std::uint64_t(0x01020304u) << 16); assign.destinationX = 5; assign.destinationY = 4;
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(assign, bytes) && bytes[6] == 14 && bytes[40] == 3 && bytes[42] == 4 &&
		bytes[45] == 1 && bytes[49] == 5 && bytes[50] == 4 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, assign),
		"set-assignment is kind 14 and packs the merc (slot, incarnation), code and parameter");
	auto noMerc = assign; noMerc.decision = 0x0003u;
	auto noSlot = assign; noSlot.decision = 0xFFFFu | (std::uint64_t(7) << 16);
	auto wide = assign; wide.decision |= std::uint64_t(1) << 48;
	auto unknown = assign; unknown.destinationX = 10;
	auto unescort = assign; unescort.destinationX = 9; unescort.destinationY = 0;
	auto none = assign; none.destinationX = 0;
	auto grouped = assign; grouped.group = f.groups.groups[0].id;
	CHECK(!ValidCoopCampaignActionRequest(noMerc) && !ValidCoopCampaignActionRequest(noSlot) &&
		!ValidCoopCampaignActionRequest(wide) && !ValidCoopCampaignActionRequest(unknown) &&
		!ValidCoopCampaignActionRequest(none) && !ValidCoopCampaignActionRequest(grouped),
		"an assignment names exactly one merc identity and a known co-op assignment code");
	CHECK(ValidCoopCampaignActionRequest(unescort) && allowed(unescort) == CoopCampaignActionOutcome::Applied,
		"unescort is the last known code");
	CHECK(allowed(assign) == CoopCampaignActionOutcome::Applied, "any ready player may assign a merc on the map");
	CHECK(allowed(assign, false) == CoopCampaignActionOutcome::Unavailable, "a loaded tactical world blocks assignments");
	CoopCampaignArrival npc; npc.decision = 1; npc.kind = CoopCampaignArrivalKind::WildernessNpc;
	npc.stage = CoopCampaignArrivalStage::Pending; npc.x = 10; npc.y = 1; npc.pendingCount = 1;
	f.observeArrival(npc);
	assign.controlRevision = f.status.value().timeControlRevision;
	CHECK(allowed(assign) == CoopCampaignActionOutcome::Unavailable, "a pending arrival decision comes first");
}

void ContractDecisions()
{
	Fixture f;
	const auto allowed = [&](const CoopCampaignActionRequest& r, bool strategic = true) {
		return ValidateCoopCampaignActionRequest(r, f.status.value(), f.groups, f.identities[1], true, true, strategic);
	};
	const std::uint64_t merc = 0x0002u | (std::uint64_t(9) << 16);
	auto extend = f.request(); extend.action = CoopCampaignAction::ExtendContract; extend.group = {};
	extend.decision = merc; extend.destinationX = 2; extend.destinationY = 0;
	auto dismiss = extend; dismiss.action = CoopCampaignAction::DismissMerc; dismiss.destinationX = 0;
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(extend, bytes) && bytes[6] == 15 && bytes[49] == 2 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, extend),
		"extend-contract is kind 15 with the packed merc and a length code");
	CHECK(EncodeCoopCampaignActionRequest(dismiss, bytes) && bytes[6] == 16 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, dismiss),
		"dismiss is kind 16 with only the packed merc");
	auto tooLong = extend; tooLong.destinationX = 4;
	auto noLength = extend; noLength.destinationX = 0;
	auto dismissWithLength = dismiss; dismissWithLength.destinationX = 1;
	auto noMerc = dismiss; noMerc.decision = 0;
	CHECK(!ValidCoopCampaignActionRequest(tooLong) && !ValidCoopCampaignActionRequest(noLength) &&
		!ValidCoopCampaignActionRequest(dismissWithLength) && !ValidCoopCampaignActionRequest(noMerc),
		"contract lengths are 1-3 and a dismissal names only the merc");
	CHECK(allowed(extend) == CoopCampaignActionOutcome::Applied && allowed(dismiss) == CoopCampaignActionOutcome::Applied,
		"any ready player may extend or dismiss on the map");
	CHECK(allowed(extend, false) == CoopCampaignActionOutcome::Unavailable, "a loaded tactical world blocks contract decisions");
	auto clock = f.status.value(); clock.contractsDue = 1;
	CHECK(f.status.observe(clock, f.identities, 2), "observe an ended contract");
	extend.controlRevision = f.status.value().timeControlRevision;
	CHECK(allowed(extend) == CoopCampaignActionOutcome::Applied, "ended contracts are decided while the clock is held");
	CoopCampaignTimeRequest time{1, f.status.value().timeControlRevision, 1, CoopCampaignTimeAction::SixtyMinutes};
	CHECK(ValidateCoopCampaignTimeRequest(time, f.status.value(), f.status.value().timeLeader, true, true) ==
		CoopCampaignTimeOutcome::NativeBlocked && !IsZero(f.status.value().timeLeader),
		"time cannot run while a contract awaits its decision");
	auto won = f.status.value(); won.contractsDue = 0; won.campaignComplete = true;
	CHECK(f.status.observe(won, f.identities, 2), "observe the campaign won");
	extend.controlRevision = f.status.value().timeControlRevision;
	CHECK(allowed(extend) == CoopCampaignActionOutcome::Unavailable, "a won campaign takes no further map actions");
	CoopCampaignTimeRequest after{1, f.status.value().timeControlRevision, 2, CoopCampaignTimeAction::SixtyMinutes};
	CHECK(ValidateCoopCampaignTimeRequest(after, f.status.value(), f.status.value().timeLeader, true, true) ==
		CoopCampaignTimeOutcome::NativeBlocked, "time cannot run once the campaign is won");
}

void TimeLeadTransfer()
{
	Fixture f;
	auto lead = f.request(); lead.action = CoopCampaignAction::TransferTimeLead; lead.group = {};
	lead.destinationX = lead.destinationY = 0;
	CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
	CHECK(EncodeCoopCampaignActionRequest(lead, bytes) && bytes[6] == 17 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, lead),
		"transfer-time-lead is kind 17 and carries no fields");
	auto noisy = lead; noisy.decision = 1;
	CHECK(!ValidCoopCampaignActionRequest(noisy), "a time-lead transfer names nothing");
	const auto& status = f.status.value();
	const auto leader = status.timeLeader;
	const auto other = leader == f.identities[0] ? f.identities[1] : f.identities[0];
	CHECK(ValidateCoopCampaignActionRequest(lead, status, f.groups, leader, true, true, true) == CoopCampaignActionOutcome::Applied,
		"the leader may hand the time controls to the other ready player");
	CHECK(ValidateCoopCampaignActionRequest(lead, status, f.groups, other, true, true, true) == CoopCampaignActionOutcome::Unauthorized,
		"nobody may take the controls from a ready leader");
	auto away = status; away.phase = CoopCampaignPhase::Strategic; away.timeLeaderIdle = true;
	CHECK(ValidateCoopCampaignActionRequest(lead, away, f.groups, other, true, true, true) == CoopCampaignActionOutcome::Applied &&
		ValidateCoopCampaignActionRequest(lead, away, f.groups, other, false, true, true) == CoopCampaignActionOutcome::NotReady,
		"after a minute without anything from the leader, another ready player may");
	auto pass = f.arrival(CoopCampaignAction::PassIdleInterrupt); pass.decision = 44;
	CHECK(EncodeCoopCampaignActionRequest(pass, bytes) && bytes[6] == 26 &&
		DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, pass),
		"passing an idle player's interrupt is kind 26 and names the interrupt");
	auto unnamed = pass; unnamed.decision = 0;
	auto fight = status; fight.phase = CoopCampaignPhase::Tactical;
	CHECK(!ValidCoopCampaignActionRequest(unnamed) && ValidateCoopCampaignActionRequest(pass, fight, f.groups, other, true, true, false) ==
		CoopCampaignActionOutcome::Unavailable, "not while its player may still answer");
	fight.interruptUnanswered = true;
	CHECK(ValidateCoopCampaignActionRequest(pass, fight, f.groups, other, true, true, false) == CoopCampaignActionOutcome::Applied,
		"after that minute it may be passed");
	fight.gamePaused = true; fight.compressionActive = false; fight.surrenderOffer = 4;
	CHECK(ValidCoopCampaignStatus(fight) && ValidateCoopCampaignActionRequest(pass, fight, f.groups, other, true, true, false) ==
		CoopCampaignActionOutcome::Unavailable, "a surrender offer comes first");
	auto clock = status; clock.readyPeers = 1;
	CoopCampaignStatusLedger offline; CHECK(offline.beginSession(1), "third ledger");
	const PeerIdentity both[] = {f.identities[0], f.identities[1]};
	CHECK(offline.observe(clock, both, 2), "both ready first");
	const auto elected = offline.value().timeLeader;
	const auto claimer = elected == f.identities[0] ? f.identities[1] : f.identities[0];
	const PeerIdentity rest[] = {claimer};
	CHECK(offline.observe(clock, rest, 1) && !offline.value().timeLeaderReady, "the elected leader went offline");
	auto claim = lead; claim.controlRevision = offline.value().timeControlRevision;
	CHECK(ValidateCoopCampaignActionRequest(claim, offline.value(), f.groups, claimer, true, true, true) ==
		CoopCampaignActionOutcome::Applied, "a ready player may take the controls from an offline leader");
	CHECK(ValidateCoopCampaignActionRequest(claim, offline.value(), f.groups, elected, true, true, true) ==
		CoopCampaignActionOutcome::Unavailable, "a lone leader has nobody to hand the controls to");
	const auto revision = offline.value().leadershipRevision, control = offline.value().timeControlRevision;
	CHECK(offline.transferTimeLeadership(claimer) && offline.value().timeLeader == claimer && offline.value().timeLeaderReady &&
		offline.value().leadershipRevision == revision + 1 && offline.value().timeControlRevision == control + 1,
		"the transfer is a new leadership and control revision");
	CHECK(!offline.transferTimeLeadership(claimer) && !offline.transferTimeLeadership({}),
		"no transfer to the current leader or to nobody");
}

// Stock's YES/NO box about pay, an escort or treatment: either player answers,
// and nothing else goes on until then.
void NpcQuestions()
{
	Fixture f;
	auto asked = f.status.value(); asked.phase = CoopCampaignPhase::Tactical; asked.npcQuestion = true;
	asked.gamePaused = true; asked.compressionActive = false; asked.securedSector = 5;
	CHECK(ValidCoopCampaignStatus(asked), "a question in a secured sector");
	const auto& leader = asked.timeLeader;
	const auto other = leader == f.identities[0] ? f.identities[1] : f.identities[0];
	const auto allowed = [&](const CoopCampaignActionRequest& request, const CoopCampaignStatus& status, const PeerIdentity& peer) {
		return ValidateCoopCampaignActionRequest(request, status, f.groups, peer, true, true, false);
	};
	for (const auto action : {CoopCampaignAction::AnswerNpcYes, CoopCampaignAction::AnswerNpcNo})
	{
		auto answer = f.arrival(action); answer.decision = 3;
		CoopCampaignActionRequestBytes bytes{}; CoopCampaignActionRequest decoded;
		CHECK(EncodeCoopCampaignActionRequest(answer, bytes) && bytes[6] == (action == CoopCampaignAction::AnswerNpcYes ? 27 : 28) &&
			DecodeCoopCampaignActionRequest(bytes.data(), bytes.size(), decoded) && SameCoopCampaignActionRequest(decoded, answer),
			"the answers are kinds 27 and 28 and name the question");
		auto unnamed = answer; unnamed.decision = 0;
		CHECK(!ValidCoopCampaignActionRequest(unnamed), "an answer without a question is none");
		CHECK(allowed(answer, asked, leader) == CoopCampaignActionOutcome::Applied &&
			allowed(answer, asked, other) == CoopCampaignActionOutcome::Applied, "either player may answer");
		auto over = asked; over.npcQuestion = false;
		CHECK(allowed(answer, over, other) == CoopCampaignActionOutcome::Stale, "the other player was first");
		auto surrender = asked; surrender.surrenderOffer = 4;
		CHECK(allowed(answer, surrender, other) == CoopCampaignActionOutcome::Stale, "a surrender offer comes first");
	}
	auto leave = f.arrival(CoopCampaignAction::ReturnToMap); leave.decision = 5;
	CHECK(allowed(leave, asked, other) == CoopCampaignActionOutcome::Unavailable, "nobody leaves while somebody waits for an answer");
	asked.npcQuestion = false;
	CHECK(allowed(leave, asked, other) == CoopCampaignActionOutcome::Applied, "afterwards they may");
}

void ReceiptsAndSerialization()
{
	Fixture f; unsigned executions = 0;
	auto apply = [&](const CoopCampaignActionRequest& r) {
		++executions;
		CHECK(f.status.value().timeControlRevision > r.controlRevision && f.authority.deliveries()[1].pending,
			"global barrier and bounded receipt are reserved before native mutation");
		return CoopCampaignActionNativeResult{CoopCampaignActionOutcome::Applied, 0};
	};
	auto first = f.request();
	CHECK(f.authority.submit(first, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 1, "non-time-leader can execute shared campaign action");
	// The server observes the groups again before the next order, so the other
	// player's order for the same squad meets it on its way.
	auto& marched = f.groups.groups[0];
	marched.betweenSectors = true; marched.nextX = 10; marched.nextY = 1; ++f.groups.revision;
	CHECK(f.authority.submit(first, f.peers[0], true, true, true, f.status, f.groups, apply) && executions == 1 &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Unavailable, "the second order for the same squad finds it gone");
	marched.betweenSectors = false; marched.nextX = marched.nextY = 0; ++f.groups.revision;
	f.authority.delivered(0);
	CHECK(f.authority.submit(first, f.peers[1], false, false, false, f.status, f.groups, apply) && executions == 1 &&
		f.authority.deliveries()[1].result.outcome == CoopCampaignActionOutcome::Applied, "exact duplicate preserves historical success through resync");
	auto second = f.request(2);
	CHECK(!f.authority.submit(second, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 1, "pending receipt backpressures newer request");
	f.authority.delivered(1);
	auto conflict = f.request();
	CHECK(!f.authority.submit(conflict, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 1,
		"same request id with refreshed revision cannot execute");
	CHECK(f.authority.submit(second, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 2, "newer request after delivery uses fresh barrier");
	f.authority.delivered(1);
	CHECK(!f.authority.submit(first, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 2, "old replay cannot replace most recent receipt");
	conflict = f.request();
	CHECK(!f.authority.submit(conflict, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 2, "older request id with current revisions cannot execute");
	auto nativeReject = [&](const CoopCampaignActionRequest&) { ++executions; return CoopCampaignActionNativeResult{CoopCampaignActionOutcome::NativeRejected, 9}; };
	auto rejected = f.request(3);
	CHECK(f.authority.submit(rejected, f.peers[1], true, true, true, f.status, f.groups, nativeReject) && executions == 3 &&
		f.authority.deliveries()[1].result.outcome == CoopCampaignActionOutcome::NativeRejected && f.authority.deliveries()[1].result.nativeDetail == 9 &&
		f.status.value().timeControlRevision > rejected.controlRevision, "native refusal consumes barrier and captures exact native reason");
	f.authority.delivered(1);
	CHECK(f.authority.submit(rejected, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 3 &&
		f.authority.deliveries()[1].result.outcome == CoopCampaignActionOutcome::NativeRejected, "rejected duplicate never springs to life later");
	f.authority.delivered(1);
	auto unready = f.request(4);
	CHECK(f.authority.submit(unready, f.peers[1], false, true, true, f.status, f.groups, apply) && executions == 3 &&
		f.authority.deliveries()[1].result.outcome == CoopCampaignActionOutcome::NotReady &&
		f.authority.reconcile(f.peers, 2) && f.authority.deliveries()[1].pending, "unready terminal outcome survives same-transport resync");
	f.authority.delivered(1);
	CHECK(f.authority.submit(unready, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 3 &&
		f.authority.deliveries()[1].result.outcome == CoopCampaignActionOutcome::NotReady, "later readiness does not execute rejected request");
	f.authority.delivered(1);
	auto maximum = f.request(UINT64_MAX);
	CHECK(f.authority.submit(maximum, f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 4, "last representable request id executes once");
	f.authority.delivered(1);
	CHECK(!f.authority.submit(f.request(1), f.peers[1], true, true, true, f.status, f.groups, apply) && executions == 4, "request id cannot wrap to one on same transport");
}
void TransportAndFailure()
{
	Fixture f; unsigned executions = 0;
	auto apply = [&](const CoopCampaignActionRequest&) { ++executions; return CoopCampaignActionNativeResult{CoopCampaignActionOutcome::Applied, 0}; };
	auto r = f.request();
	CHECK(!f.authority.submit(r, {}, true, true, true, f.status, f.groups, apply) &&
		!f.authority.submit(r, {Identity(9), TransportPeer{9}}, true, true, true, f.status, f.groups, apply) && !executions,
		"empty and unregistered authenticated bindings cannot reserve receipts or execute");
	CHECK(f.authority.submit(r, f.peers[0], true, true, true, f.status, f.groups, apply), "pending old transport receipt");
	const auto saved = f.authority.deliveries()[0];
	CoopCampaignActionAuthority::Peer bad[2]{f.peers[0], f.peers[0]};
	CHECK(!f.authority.reconcile(bad, 2) && f.authority.deliveries()[0].pending &&
		SameCoopCampaignActionRequest(saved.result.request, f.authority.deliveries()[0].result.request), "bad peer reconciliation preserves receipts");
	bad[1] = f.peers[1]; bad[1].transport = bad[0].transport;
	CHECK(!f.authority.reconcile(bad, 2) && !f.authority.reconcile(nullptr, 1) && !f.authority.reconcile(f.peers, 5), "duplicate transports, missing and oversized peer arrays rejected");
	const auto old = f.peers[0]; f.peers[0].transport = TransportPeer{3};
	CHECK(f.authority.reconcile(f.peers, 2) && !f.authority.deliveries()[0].pending &&
		!f.authority.submit(f.request(2), old, true, true, true, f.status, f.groups, apply) && executions == 1,
		"replacement transport drops old receipt and queued old-transport request");
	CHECK(f.authority.submit(f.request(), f.peers[0], true, true, true, f.status, f.groups, apply) && executions == 2,
		"replacement transport starts its own request sequence with current observations");
	f.authority.delivered(0);
	auto fail = [&](const CoopCampaignActionRequest&) { ++executions; return CoopCampaignActionNativeResult{CoopCampaignActionOutcome::Failed, 10}; };
	r = f.request(2);
	CHECK(f.authority.submit(r, f.peers[0], true, true, true, f.status, f.groups, fail) && f.authority.failed() && executions == 3 &&
		f.authority.deliveries()[0].result.nativeDetail == 10, "native failure latches fail-stop with terminal native detail");
	f.authority.delivered(0);
	CHECK(f.authority.submit(f.request(3), f.peers[0], true, true, true, f.status, f.groups, apply) && executions == 3 &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Failed, "fresh requests cannot mutate after a native partial failure");
	CHECK(f.authority.reconcile(nullptr, 0) && f.authority.reconcile(f.peers, 2) && f.authority.failed(), "disconnect/reconnect cannot clear runtime failure");
	f.authority.clear(); CHECK(!f.authority.failed() && f.authority.reconcile(f.peers, 2), "explicit new-session reset clears failure and receipts");
	auto throws = [&](const CoopCampaignActionRequest&) -> CoopCampaignActionNativeResult { ++executions; throw std::runtime_error("native failure"); };
	CHECK(f.authority.submit(f.request(), f.peers[0], true, true, true, f.status, f.groups, throws) && f.authority.failed() && executions == 4 &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Failed, "unexpected native exception produces fail-stop receipt");
	f.authority.clear(); CHECK(f.authority.reconcile(f.peers, 2), "clear exception fixture");
	auto invalid = [&](const CoopCampaignActionRequest&) { return CoopCampaignActionNativeResult{CoopCampaignActionOutcome::Stale, 100}; };
	CHECK(f.authority.submit(f.request(), f.peers[0], true, true, true, f.status, f.groups, invalid) && f.authority.failed() &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Failed && !f.authority.deliveries()[0].result.nativeDetail,
		"unexpected callback status cannot claim a successful or unconsumed action");
}
void BattleNoticeSerialization()
{
	Fixture f;
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical;
	clock.battleNotice = {8, CoopCampaignBattleNoticeKind::Defeated, 9, 1, 0};
	CHECK(f.status.observe(clock, f.identities, 2), "native battle outcome holds tactical simulation");
	auto request = f.arrival(CoopCampaignAction::AcknowledgeBattleNotice); request.decision = 8;
	for (unsigned peer = 0; peer != 2; ++peer)
		CHECK(ValidateCoopCampaignActionRequest(request, f.status.value(), f.groups, f.identities[peer], true, true, false) ==
			CoopCampaignActionOutcome::Applied, "either ready player can acknowledge the battle without time leadership");
	CHECK(ValidateCoopCampaignActionRequest(request, f.status.value(), f.groups, f.identities[1], false, true, false) ==
		CoopCampaignActionOutcome::NotReady, "battle acknowledgement requires readiness");
	CHECK(ValidateCoopCampaignActionRequest(request, f.status.value(), f.groups, f.identities[1], true, false, false) ==
		CoopCampaignActionOutcome::Unauthorized, "battle acknowledgement requires campaign policy authorization");
	unsigned executions = 0;
	auto apply = [&](const auto&) { ++executions; return CoopCampaignActionNativeResult{CoopCampaignActionOutcome::Applied, 0}; };
	CHECK(f.authority.submit(request, f.peers[1], true, true, false, f.status, f.groups, apply) && executions == 1,
		"nonleader acknowledgement consumes one shared control revision before native mutation");
	CHECK(f.authority.submit(request, f.peers[0], true, true, false, f.status, f.groups, apply) && executions == 1 &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Stale, "competing peer cannot acknowledge twice");
	clock = f.status.value(); clock.battleNotice = {}; clock.phase = CoopCampaignPhase::Transition;
	CHECK(f.status.observe(clock, f.identities, 2), "consumed notice leaves a paused transition");
	CHECK(f.authority.submit(request, f.peers[1], false, false, false, f.status, f.groups, apply) && executions == 1 &&
		f.authority.deliveries()[1].result.outcome == CoopCampaignActionOutcome::Applied,
		"duplicate acknowledgement replays retained receipt without rerunning native continuation");
	f.authority.delivered(0); ++request.requestId; request.controlRevision = f.status.value().timeControlRevision;
	CHECK(f.authority.submit(request, f.peers[0], true, true, false, f.status, f.groups, apply) && executions == 1 &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Unavailable,
		"fresh request cannot restart an acknowledged transition");
	clock.phase = CoopCampaignPhase::Tactical;
	CHECK(f.status.observe(clock, f.identities, 2), "new tactical context without any notice");
	f.authority.delivered(0); ++request.requestId; request.controlRevision = f.status.value().timeControlRevision;
	CHECK(f.authority.submit(request, f.peers[0], true, true, false, f.status, f.groups, apply) && executions == 1 &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Stale, "old notice cannot target a later battle");
}

void MilitiaBattleNoticeOnTheMap()
{
	Fixture f;
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Strategic; clock.gamePaused = true;
	clock.battleNotice = {12, CoopCampaignBattleNoticeKind::MilitiaDefeated, 9, 2, 0, false, 1, 0};
	CHECK(f.status.observe(clock, f.identities, 2), "an autoresolved militia battle holds the map");
	auto ack = f.arrival(CoopCampaignAction::AcknowledgeBattleNotice); ack.decision = 12;
	for (unsigned peer = 0; peer != 2; ++peer)
		CHECK(ValidateCoopCampaignActionRequest(ack, f.status.value(), f.groups, f.identities[peer], true, true, true) ==
			CoopCampaignActionOutcome::Applied, "either ready player acknowledges a militia notice on the map");
	auto stale = ack; stale.decision = 11;
	CHECK(ValidateCoopCampaignActionRequest(stale, f.status.value(), f.groups, f.identities[0], true, true, true) ==
		CoopCampaignActionOutcome::Stale, "only the shown notice can be acknowledged");
	auto assign = f.request(); assign.action = CoopCampaignAction::SetAssignment; assign.group = {};
	assign.decision = 0x0003u | (std::uint64_t(0x01020304u) << 16); assign.destinationX = 5; assign.destinationY = 4;
	assign.controlRevision = f.status.value().timeControlRevision;
	CHECK(ValidateCoopCampaignActionRequest(assign, f.status.value(), f.groups, f.identities[1], true, true, true) ==
		CoopCampaignActionOutcome::Unavailable, "map actions wait for the militia notice");
	clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical;
	clock.battleNotice = {13, CoopCampaignBattleNoticeKind::Defeated, 9, 1, 0};
	CHECK(f.status.observe(clock, f.identities, 2), "a tactical defeat notice");
	clock = f.status.value(); clock.phase = CoopCampaignPhase::Strategic;
	CHECK(!f.status.observe(clock, f.identities, 2), "a tactical defeat notice cannot appear on the map");
	clock.battleNotice = {14, CoopCampaignBattleNoticeKind::SectorLost, 10, 1, 0, true};
	CHECK(f.status.observe(clock, f.identities, 2), "a lost town on the map");
	auto lost = f.arrival(CoopCampaignAction::AcknowledgeBattleNotice); lost.decision = 14;
	CHECK(ValidateCoopCampaignActionRequest(lost, f.status.value(), f.groups, f.identities[0], true, true, true) ==
		CoopCampaignActionOutcome::Applied, "a sector-lost notice is acknowledged on the map");
}

// The map a player opens over a loaded sector takes these three as well; whether this
// merc can be reached is the server's to find out.
void MapOrdersOverASector()
{
	Fixture f;
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical;
	CHECK(f.status.observe(clock, f.identities, 2), "a battle in a loaded sector");
	const auto order = [&](CoopCampaignAction action) {
		auto request = f.request();
		request.action = action; request.group = {}; request.destinationX = request.destinationY = 0;
		request.decision = 0x0003u | (std::uint64_t(0x01020304u) << 16);
		if (action != CoopCampaignAction::DismissMerc) request.destinationX = 2;
		request.controlRevision = f.status.value().timeControlRevision;
		return request;
	};
	const auto judged = [&](const CoopCampaignActionRequest& request) {
		return ValidateCoopCampaignActionRequest(request, f.status.value(), f.groups, f.identities[1], true, true, false);
	};
	constexpr CoopCampaignAction Orders[] = {CoopCampaignAction::SetAssignment, CoopCampaignAction::ExtendContract,
		CoopCampaignAction::DismissMerc};
	for (const CoopCampaignAction action : Orders)
		CHECK(CoopCampaignActionWorksOverASector(action) && judged(order(action)) == CoopCampaignActionOutcome::Applied,
			"an order about one merc goes to the server from the battle too");
	auto travel = f.request();
	travel.controlRevision = f.status.value().timeControlRevision;
	CHECK(!CoopCampaignActionWorksOverASector(CoopCampaignAction::Travel) && judged(travel) == CoopCampaignActionOutcome::Unavailable,
		"the travel order stays one for the map alone");
	unsigned executions = 0;
	const auto apply = [&](const auto&) { ++executions; return CoopCampaignActionNativeResult{CoopCampaignActionOutcome::Applied, 1}; };
	const auto extend = order(CoopCampaignAction::ExtendContract);
	CHECK(f.authority.submit(extend, f.peers[1], true, true, false, f.status, f.groups, apply) && executions == 1 &&
		f.authority.submit(extend, f.peers[1], true, true, false, f.status, f.groups, apply) && executions == 1,
		"a contract is paid once");
	const auto refusedWhile = [&](const char* what) {
		CHECK(f.status.observe(clock, f.identities, 2), "the sector changes");
		for (const CoopCampaignAction action : Orders)
			CHECK(judged(order(action)) == CoopCampaignActionOutcome::Unavailable, what);
	};
	clock = f.status.value(); clock.surrenderOffer = 8;
	refusedWhile("not while the enemies ask for a surrender");
	clock = f.status.value(); clock.surrenderOffer = 0; clock.battleNotice = {9, CoopCampaignBattleNoticeKind::Defeated, 9, 1, 0};
	refusedWhile("not while the end of a battle is told");
	clock = f.status.value(); clock.battleNotice = {}; clock.phase = CoopCampaignPhase::Transition;
	refusedWhile("not while the sector is left");
	clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical; clock.securedSector = 5;
	CHECK(f.status.observe(clock, f.identities, 2), "a won sector");
	for (const CoopCampaignAction action : Orders)
		CHECK(judged(order(action)) == CoopCampaignActionOutcome::Applied, "in a won sector as well");
	clock = f.status.value(); clock.autoBandage = true;
	refusedWhile("not while stock bandages the team");
}

void SurrenderSerialization()
{
	Fixture f;
	auto clock = f.status.value(); clock.phase = CoopCampaignPhase::Tactical; clock.surrenderOffer = 8;
	CHECK(f.status.observe(clock, f.identities, 2), "native tactical surrender hold publishes");
	auto request = f.arrival(CoopCampaignAction::DeclineSurrender); request.decision = 8;
	for (unsigned peer = 0; peer != 2; ++peer)
		CHECK(ValidateCoopCampaignActionRequest(request, f.status.value(), f.groups, f.identities[peer], true, true, false) ==
			CoopCampaignActionOutcome::Applied, "either ready player can answer without strategic or time-leader authority");
	CHECK(ValidateCoopCampaignActionRequest(request, f.status.value(), f.groups, f.identities[1], false, true, false) ==
		CoopCampaignActionOutcome::NotReady, "tactical dialog still requires campaign readiness");
	CHECK(ValidateCoopCampaignActionRequest(request, f.status.value(), f.groups, f.identities[1], true, false, false) ==
		CoopCampaignActionOutcome::Unauthorized, "authorization remains distinct from readiness");
	unsigned executed = 0;
	auto apply = [&](const auto&) { ++executed; return CoopCampaignActionNativeResult{CoopCampaignActionOutcome::Applied, 0}; };
	CHECK(f.authority.submit(request, f.peers[1], true, true, false, f.status, f.groups, apply) && executed == 1,
		"nonleader answer consumes the shared barrier before one native call");
	auto competing = request; competing.action = CoopCampaignAction::AcceptSurrender;
	CHECK(f.authority.submit(competing, f.peers[0], true, true, false, f.status, f.groups, apply) && executed == 1 &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Stale,
		"simultaneous conflicting answer cannot run the continuation twice");
	clock = f.status.value(); clock.surrenderOffer = 0;
	CHECK(f.status.observe(clock, f.identities, 2), "native completion clears the offer before the next request");
	CHECK(f.authority.submit(request, f.peers[1], false, false, false, f.status, f.groups, apply) && executed == 1 &&
		f.authority.deliveries()[1].result.outcome == CoopCampaignActionOutcome::Applied,
		"duplicate after completion/resync returns the historical outcome without replay");
	f.authority.delivered(0); ++competing.requestId; competing.controlRevision = f.status.value().timeControlRevision;
	CHECK(f.authority.submit(competing, f.peers[0], true, true, false, f.status, f.groups, apply) && executed == 1 &&
		f.authority.deliveries()[0].result.outcome == CoopCampaignActionOutcome::Stale,
		"fresh request ID cannot answer an offer that another peer consumed");
}

// Why stock will not let a squad travel goes with the refused order, and only with it.
void TravelRefusal()
{
	CoopCampaignActionResult result;
	result.request.sessionEpoch = result.request.controlRevision = result.request.groupsRevision = result.request.requestId = 1;
	result.request.action = CoopCampaignAction::Travel; result.request.group = {1, 1};
	result.request.destinationX = 10; result.request.destinationY = 1;
	result.controlRevision = result.groupsRevision = 2;
	result.outcome = CoopCampaignActionOutcome::NativeRejected;
	for (const unsigned sentence : {0u, 33u, 49u})
		for (const unsigned member : {0u, 1u, 9u, 127u})
		{
			result.nativeDetail = EncodeCoopCampaignTravelRefusal({static_cast<std::uint8_t>(sentence), static_cast<std::uint8_t>(member)});
			CoopCampaignActionResultBytes bytes; CoopCampaignActionResult received;
			CHECK(EncodeCoopCampaignActionResult(result, bytes) && DecodeCoopCampaignActionResult(bytes.data(), bytes.size(), received),
				"the refusal fits the result as it is");
			const auto refusal = ReadCoopCampaignTravelRefusal(received);
			CHECK(refusal && refusal->sentence == sentence && refusal->member == member, "sentence and merc arrive");
		}
	CHECK(EncodeCoopCampaignTravelRefusal({50, 0}) == 0 && EncodeCoopCampaignTravelRefusal({33, 128}) == 0,
		"what does not fit is not sent as something else");
	auto other = result; other.request.action = CoopCampaignAction::EnterSector;
	CHECK(!ReadCoopCampaignTravelRefusal(other), "another action's detail is no sentence");
	other = result; other.outcome = CoopCampaignActionOutcome::Failed;
	CHECK(!ReadCoopCampaignTravelRefusal(other), "nor is a failure's");
	for (const unsigned plain : {0u, 1u, 6u, 0x7FFFu, 0x8032u})
	{
		other = result; other.nativeDetail = static_cast<std::uint16_t>(plain);
		CHECK(!ReadCoopCampaignTravelRefusal(other), "a plain code or an unknown sentence is none");
	}
}

}
int main() { TravelRefusal(); BattleNoticeSerialization(); MilitiaBattleNoticeOnTheMap();  Codec(); MapOrdersOverASector(); SurrenderSerialization(); PolicyAndState(); CoordinationQuestion(); HandOverInALoadedSector(); ReturnToMapFromSecuredSector(); EnterSectorForPeacefulPlay(); TakeExitGridFromSecuredSector(); ExitSectorFromSecuredSector(); RetreatFromABattle(); AutoBandageInSecuredSector(); SetAssignmentOnTheMap(); ContractDecisions(); TimeLeadTransfer(); NpcQuestions(); ReceiptsAndSerialization(); TransportAndFailure(); return failures ? 1 : 0; }
