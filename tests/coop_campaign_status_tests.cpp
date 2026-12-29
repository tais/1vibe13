#include "CoopCampaignStatus.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cwchar>
// The Screen may have sgp/msvc_compat.h's macro of this name before it includes the header.
#define swprintf(buffer, ...) TheMacroOfMsvcCompat(buffer)
#include <Ja2/FullEngineCoopClientCampaignStatusText.h>
#undef swprintf

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
PeerIdentity Peer(unsigned n) { PeerIdentity p{}; p[0] = static_cast<std::uint8_t>(n); return p; }
CoopCampaignStatus Sample()
{
	CoopCampaignStatus s;
	s.sessionEpoch = 0x0102030405060708ull; s.revision = 9; s.worldSeconds = 111661;
	s.phase = CoopCampaignPhase::Tactical; s.timeLeader = Peer(3);
	s.leadershipRevision = 1; s.timeLeaderReady = true; s.readyPeers = 2;
	return s;
}
void TestCodec()
{
	auto s = Sample();
	CoopCampaignStatusBytes bytes{};
	CHECK(EncodeCoopCampaignStatus(s, bytes), "valid status encodes");
	CoopCampaignStatusBytes expected{{
		'J','2','C','T',1,0,1,0, 8,7,6,5,4,3,2,1,
		9,0,0,0,0,0,0,0, 0x2d,0xb4,1,0, 3,1,17,2,
		3,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
		1,0,0,0,0,0,0,0, 1,0,0,0,0,0,0,0}};
	CHECK(bytes == expected, "exact 128-byte little endian wire layout, canonical empty arrival tail");
	CoopCampaignStatus out;
	CHECK(DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) && SameCoopCampaignStatus(s, out),
		"status roundtrips exactly");
	for (unsigned phase = 1; phase <= 4; ++phase)
		for (int mode = -1; mode <= 5; ++mode)
			for (unsigned flags = 0; flags != 16; ++flags)
			{
				auto candidate = s; candidate.phase = static_cast<CoopCampaignPhase>(phase);
				candidate.compressionMode = static_cast<std::int8_t>(mode);
				candidate.gamePaused = flags & 1; candidate.pauseLocked = flags & 2;
				candidate.compressionActive = flags & 4; candidate.timeInterrupted = flags & 8;
				const bool valid = !candidate.compressionActive || (!candidate.gamePaused && mode != 0);
				auto encoded = expected;
				CHECK(EncodeCoopCampaignStatus(candidate, encoded) == valid, "native flags validated");
				if (valid) CHECK(DecodeCoopCampaignStatus(encoded.data(), encoded.size(), out) &&
					SameCoopCampaignStatus(candidate, out), "all valid modes and flags roundtrip");
				else CHECK(encoded == expected, "invalid encoder leaves output untouched");
			}
	for (std::size_t size = 0; size <= bytes.size() + 1; ++size)
	{
		if (size == bytes.size()) continue;
		out = s;
		CHECK(!DecodeCoopCampaignStatus(bytes.data(), size, out) && SameCoopCampaignStatus(s, out),
			"every non-exact width rejected transactionally without reading beyond buffer");
	}
	CHECK(!DecodeCoopCampaignStatus(nullptr, bytes.size(), out), "null buffer rejected");
	for (unsigned at : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u})
	{
		auto bad = bytes; bad[at] ^= 0xff; out = s;
		CHECK(!DecodeCoopCampaignStatus(bad.data(), bad.size(), out) && SameCoopCampaignStatus(s, out),
			"wrong magic/version/kind/reserved rejected transactionally");
	}
	for (unsigned kind = 0; kind != 11; ++kind)
	{
		auto bad = bytes; out = s;
		switch (kind)
		{
			case 0: std::fill(bad.begin() + 8, bad.begin() + 16, 0); break;
			case 1: std::fill(bad.begin() + 16, bad.begin() + 24, 0); break;
			case 2: bad[28] = 0; break;
			case 3: bad[28] = 5; break;
			case 4: bad[29] = 7; break;
			case 5: bad[30] |= 64; break;
			case 6: bad[31] = 5; break;
			case 7: bad[31] = 0; break;
			case 8: bad[32] = 0; break;
			case 9: bad[48] = 0; break;
			case 10: bad[56] = 0; break;
		}
		CHECK(!DecodeCoopCampaignStatus(bad.data(), bad.size(), out) && SameCoopCampaignStatus(s, out),
			"semantic corruption rejected without replacing committed observation");
	}
}
// A player who is here but does nothing: two bits beside the won campaign's.
// They change what the other player may do, not the time state, so an order
// under way stays good.
void TestIdlePlayer()
{
	auto s = Sample();
	s.phase = CoopCampaignPhase::Strategic;
	auto idle = s; idle.timeLeaderIdle = true;
	CoopCampaignStatusBytes bytes{};
	CoopCampaignStatus out;
	CHECK(EncodeCoopCampaignStatus(idle, bytes) && bytes[126] == 2 && DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) &&
		SameCoopCampaignStatus(idle, out) && out.timeLeaderIdle && !out.interruptUnanswered && !out.campaignComplete,
		"the idle leader travels");
	CHECK(!SameCoopCampaignStatus(idle, s) && SameCoopCampaignTimeState(idle, s), "a new status, not a new time state");
	auto complete = idle; complete.campaignComplete = true;
	CHECK(EncodeCoopCampaignStatus(complete, bytes) && bytes[126] == 3, "beside the won campaign");
	bytes[126] = 16;
	CHECK(!DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out), "an unknown bit is refused");
	auto offline = idle; offline.timeLeaderReady = false;
	auto battle = idle; battle.phase = CoopCampaignPhase::Tactical;
	CHECK(!ValidCoopCampaignStatus(offline) && !ValidCoopCampaignStatus(battle), "only a leader who is here, on the map");
	battle.timeLeaderIdle = false; battle.interruptUnanswered = true;
	CHECK(EncodeCoopCampaignStatus(battle, bytes) && bytes[126] == 4 && DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) &&
		SameCoopCampaignStatus(battle, out) && out.interruptUnanswered, "the unanswered interrupt travels");
	battle.phase = CoopCampaignPhase::Strategic;
	CHECK(!ValidCoopCampaignStatus(battle), "only in a sector");
}
// Somebody asks the squad something: a third bit there. It holds the game, so it
// is part of the time state: an order given before the question goes stale.
void TestNpcQuestion()
{
	auto s = Sample();
	s.phase = CoopCampaignPhase::Tactical; s.gamePaused = true; s.compressionActive = false;
	auto asked = s; asked.npcQuestion = true;
	CoopCampaignStatusBytes bytes{};
	CoopCampaignStatus out;
	CHECK(EncodeCoopCampaignStatus(asked, bytes) && bytes[126] == 8 && DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) &&
		SameCoopCampaignStatus(asked, out) && out.npcQuestion, "the open question travels");
	CHECK(!SameCoopCampaignTimeState(asked, s), "a new time state");
	auto running = asked; running.gamePaused = false;
	auto map = asked; map.phase = CoopCampaignPhase::Strategic;
	CHECK(!ValidCoopCampaignStatus(running) && !ValidCoopCampaignStatus(map), "only in a sector, with the clock stopped");
}
// S5c: the player's pause travels in byte 30's bit 32, only on the paused,
// stopped strategic map, and is part of the time-control state.
void TestPlayerPause()
{
	auto s = Sample();
	s.phase = CoopCampaignPhase::Strategic; s.gamePaused = true; s.compressionMode = 3;
	auto paused = s; paused.playerPaused = true;
	CoopCampaignStatusBytes bytes{};
	CoopCampaignStatus out;
	CHECK(EncodeCoopCampaignStatus(paused, bytes) && bytes[30] == (1 | 16 | 32) &&
		DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) && SameCoopCampaignStatus(paused, out) && out.playerPaused,
		"the player's pause travels in byte 30's bit 32");
	CHECK(!SameCoopCampaignTimeState(paused, s), "the player's pause is part of the time-control state");
	for (unsigned kind = 0; kind != 5; ++kind)
	{
		auto bad = paused;
		switch (kind)
		{
			case 0: bad.gamePaused = false; break;
			case 1: bad.gamePaused = false; bad.compressionActive = true; break;
			case 2: bad.phase = CoopCampaignPhase::Tactical; break;
			case 3: bad.phase = CoopCampaignPhase::Transition; break;
			case 4: bad.phase = CoopCampaignPhase::Starting; break;
		}
		auto encoded = bytes;
		CHECK(!EncodeCoopCampaignStatus(bad, encoded) && encoded == bytes,
			"the player's pause stands only on the paused, stopped strategic map");
	}
	auto reserved = bytes; reserved[30] |= 64; out = s;
	CHECK(!DecodeCoopCampaignStatus(reserved.data(), reserved.size(), out) && SameCoopCampaignStatus(s, out),
		"byte 30's high bits stay reserved");
	auto tactical = bytes; tactical[28] = static_cast<std::uint8_t>(CoopCampaignPhase::Tactical);
	CHECK(!DecodeCoopCampaignStatus(tactical.data(), tactical.size(), out), "a decoded player's pause off the map is rejected");
}
void TestSecuredSector()
{
	auto s = Sample();
	s.phase = CoopCampaignPhase::Tactical;
	s.securedSector = 0x01020304u;
	CoopCampaignStatusBytes bytes{};
	CHECK(EncodeCoopCampaignStatus(s, bytes) && bytes[121] == 4 && bytes[122] == 3 && bytes[123] == 2 &&
		bytes[124] == 1 && std::all_of(bytes.begin() + 125, bytes.end(), [](std::uint8_t b) { return b == 0; }),
		"secured sector occupies little-endian bytes 121-124 and leaves the tail canonical");
	CoopCampaignStatus out;
	CHECK(DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) && SameCoopCampaignStatus(s, out) &&
		out.securedSector == 0x01020304u, "secured sector roundtrips exactly");
	auto padded = bytes; padded[127] = 2; out = s;
	CHECK(!DecodeCoopCampaignStatus(padded.data(), padded.size(), out), "the auto-bandage flag is a strict boolean");
	// 5.6: stock auto-bandage runs in the secured sector, flagged in byte 127.
	auto bandaging = s; bandaging.autoBandage = true;
	CoopCampaignStatusBytes bandageBytes{};
	CHECK(EncodeCoopCampaignStatus(bandaging, bandageBytes) && bandageBytes[127] == 1 &&
		DecodeCoopCampaignStatus(bandageBytes.data(), bandageBytes.size(), out) && SameCoopCampaignStatus(bandaging, out) &&
		out.autoBandage, "auto-bandage in a secured sector travels in byte 127");
	CHECK(!SameCoopCampaignTimeState(bandaging, s), "auto-bandage is part of the time-control state");
	auto unsecured = bandaging; unsecured.securedSector = 0;
	CoopCampaignStatusBytes unsecuredBytes{};
	CHECK(!EncodeCoopCampaignStatus(unsecured, unsecuredBytes), "auto-bandage exists only in a secured sector");
	padded = bytes; padded[126] = 2;
	CHECK(!DecodeCoopCampaignStatus(padded.data(), padded.size(), out), "the completion flag is a strict boolean");
	auto won = Sample(); won.campaignComplete = true;
	CoopCampaignStatusBytes wonBytes{};
	CHECK(EncodeCoopCampaignStatus(won, wonBytes) && wonBytes[126] == 1 && DecodeCoopCampaignStatus(wonBytes.data(), wonBytes.size(), out) &&
		SameCoopCampaignStatus(won, out) && out.campaignComplete, "a won campaign travels in byte 126");
	auto notWon = won; notWon.campaignComplete = false;
	CHECK(!SameCoopCampaignTimeState(won, notWon), "campaign completion is part of the time-control state");
	auto due = Sample(); due.contractsDue = 3;
	CoopCampaignStatusBytes dueBytes{};
	CHECK(EncodeCoopCampaignStatus(due, dueBytes) && dueBytes[125] == 3 && DecodeCoopCampaignStatus(dueBytes.data(), dueBytes.size(), out) &&
		SameCoopCampaignStatus(due, out) && out.contractsDue == 3, "ended contracts awaiting a decision travel in byte 125");
	auto timeDue = due; timeDue.contractsDue = 0;
	CHECK(!SameCoopCampaignTimeState(due, timeDue), "a contract decision is part of the time-control state");
	for (auto phase : {CoopCampaignPhase::Starting, CoopCampaignPhase::Strategic, CoopCampaignPhase::Transition})
	{
		auto outside = s; outside.phase = phase;
		auto untouched = bytes;
		CHECK(!EncodeCoopCampaignStatus(outside, untouched) && untouched == bytes,
			"a secured sector exists only while the tactical world is loaded");
		auto forged = bytes; forged[28] = static_cast<std::uint8_t>(phase); out = s;
		CHECK(!DecodeCoopCampaignStatus(forged.data(), forged.size(), out), "decoder rejects a secured sector outside tactical play");
	}
	auto cleared = s; cleared.securedSector = 0;
	CHECK(!SameCoopCampaignTimeState(s, cleared), "securing or leaving a sector is a control-state change");
	// A scene skipped in a won sector: the server publishes Transition without
	// the token while it skips, then the same token with the Tactical phase.
	CoopCampaignStatusLedger ledger;
	const PeerIdentity peers[] = {Peer(3), Peer(8)};
	auto skipping = cleared; skipping.phase = CoopCampaignPhase::Transition;
	CHECK(ledger.beginSession(40) && ledger.observe(s, peers, 2) && ledger.observe(skipping, peers, 2) &&
		ledger.value().securedSector == 0 && ledger.observe(s, peers, 2) &&
		ledger.value().securedSector == s.securedSector && ledger.value().phase == CoopCampaignPhase::Tactical,
		"the secured sector leaves with the Transition of a skip and comes back with the Tactical phase");
}
void TestLedger()
{
	CoopCampaignStatusLedger ledger;
	auto clock = Sample(); const PeerIdentity first[] = {Peer(3), Peer(8)};
	CHECK(!ledger.observe(clock, first, 2) && !ledger.beginSession(0), "epoch required");
	CHECK(ledger.beginSession(30) && !ledger.beginSession(31), "session cannot silently change");
	CHECK(ledger.observe(clock, nullptr, 0) && ledger.value().revision == 1 &&
		IsZero(ledger.value().timeLeader), "no leader before any campaign-ready peer");
	CHECK(ledger.observe(clock, first, 2) && ledger.value().timeLeader == Peer(3) &&
		ledger.value().leadershipRevision == 1 && ledger.value().revision == 2,
		"first ready cohort selects deterministic lowest identity, not caller-supplied leadership");
	const auto established = ledger.value();
	CHECK(ledger.observe(clock, first, 2) && SameCoopCampaignStatus(established, ledger.value()),
		"unchanged state coalesces without revision churn");
	const PeerIdentity later[] = {Peer(1), Peer(8)};
	CHECK(ledger.observe(clock, later, 2) && ledger.value().timeLeader == Peer(3) &&
		!ledger.value().timeLeaderReady && ledger.value().leadershipRevision == 1,
		"later lower identity cannot steal an offline or retired leader's role");
	CHECK(ledger.observe(clock, nullptr, 0) && !ledger.value().timeLeaderReady &&
		ledger.value().timeLeader == Peer(3), "complete transport/world drain retains session leader");
	clock.phase = CoopCampaignPhase::Strategic; clock.worldSeconds += 60;
	CHECK(ledger.observe(clock, first, 2) && ledger.value().timeLeaderReady &&
		ledger.value().timeLeader == Peer(3) && ledger.value().leadershipRevision == 1,
		"same identity regains readiness after reconnect and tactical-to-strategic transition");
	const auto before = ledger.value();
	const PeerIdentity reversed[] = {Peer(8), Peer(3)}, duplicate[] = {Peer(3), Peer(3)}, zero[] = {{}};
	CHECK(!ledger.observe(clock, reversed, 2) && !ledger.observe(clock, duplicate, 2) &&
		!ledger.observe(clock, zero, 1) && !ledger.observe(clock, nullptr, 1) &&
		!ledger.observe(clock, first, 5), "bounded sorted nonzero ready identities required");
	--clock.worldSeconds;
	CHECK(!ledger.observe(clock, first, 2) && SameCoopCampaignStatus(before, ledger.value()),
		"clock rollback and rejected observations leave ledger unchanged");
	ledger.clear();
	CHECK(ledger.beginSession(31) && ledger.observe(clock, later, 2) && ledger.value().timeLeader == Peer(1) &&
		ledger.value().revision == 1, "new server session starts new leadership and clock lineage");
}
void TestText()
{
	auto s = Sample();
	auto text = BuildFullEngineCoopClientCampaignStatusText(&s, true);
	CHECK(std::wcscmp(text.clock.data(), L"Server day 1 07:01:01 | tactical | pause on") == 0 &&
		std::wcsstr(text.leader.data(), L"Time leader: you | 2 ready | tactical clock read-only"), "native day convention and local leader");
	s.gamePaused = false;
	text = BuildFullEngineCoopClientCampaignStatusText(&s, false);
	CHECK(std::wcsstr(text.clock.data(), L"pause off") && !std::wcsstr(text.clock.data(), L"running") &&
		std::wcsstr(text.leader.data(), L"another player"), "unpaused does not falsely promise advancing time");
	s.timeLeaderReady = false;
	text = BuildFullEngineCoopClientCampaignStatusText(&s, true);
	CHECK(std::wcsstr(text.leader.data(), L"offline"), "offline overrides stale local-leader flag");
	s.timeLeader = {}; s.leadershipRevision = 0; s.worldSeconds = UINT32_MAX;
	text = BuildFullEngineCoopClientCampaignStatusText(&s, false);
	CHECK(std::wcsstr(text.clock.data(), L"49710 06:28:15") && std::wcsstr(text.leader.data(), L"unassigned"),
		"full clock range and absent designation format within fixed bounds");
	s.sessionEpoch = 0;
	text = BuildFullEngineCoopClientCampaignStatusText(&s, true);
	CHECK(text.leader[0] == 0 && std::wcsstr(text.clock.data(), L"Waiting"), "malformed values cannot render old leader");
	text = BuildFullEngineCoopClientCampaignStatusText(nullptr, false);
	CHECK(text.leader[0] == 0 && std::wcsstr(text.clock.data(), L"Waiting"), "disconnect removes previous status text");
}

CoopCampaignArrival Battle()
{
	CoopCampaignArrival a;
	a.decision = 0x0102030405060708ull; a.kind = CoopCampaignArrivalKind::Battle;
	a.stage = CoopCampaignArrivalStage::Prepared; a.x = 10; a.y = 1; a.pendingCount = 2;
	a.involvedMercs = 4; a.uninvolvedMercs = 6; a.encounterCode = 2;
	a.nativeEnterSector = a.nativeRetreat = a.nativePlacement = true;
	a.enemiesKnown = true; a.enemies = 0x0203; a.militia = 9;
	return a;
}
void TestArrivalCodecAndText()
{
	using Kind = CoopCampaignArrivalKind; using Stage = CoopCampaignArrivalStage;
	auto s = Sample(); s.phase = CoopCampaignPhase::Strategic; s.arrival = Battle();
	CoopCampaignStatusBytes bytes;
	CHECK(EncodeCoopCampaignStatus(s, bytes), "prepared native encounter encodes");
	const std::array<std::uint8_t, 32> expected{{8,7,6,5,4,3,2,1, 3,2,60,10,1,0,2,9, 2,0,4,0,6,0,0,0, 0,0,0,0,0,0,3,2}};
	CHECK(std::equal(expected.begin(), expected.end(), bytes.begin() + 64), "exact arrival tail excludes native pointers, opponents and command authority");
	CoopCampaignStatus out;
	CHECK(DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) && SameCoopCampaignStatus(s, out), "arrival metadata roundtrips with the coherent clock");
	for (unsigned at : {74u,86u,87u,88u,89u,90u,91u,92u,93u})
	{
		auto bad = bytes; bad[at] |= at == 74 ? 128 : 32; out = s;
		CHECK(!DecodeCoopCampaignStatus(bad.data(), bad.size(), out) && SameCoopCampaignStatus(s, out), "reserved arrival bits/bytes rejected transactionally");
	}
	for (unsigned fault = 0; fault < 22; ++fault)
	{
		auto bad = s;
		switch (fault)
		{
			case 0: bad.arrival.decision = 0; break;
			case 1: bad.arrival.kind = Kind::None; break;
			case 2: bad.arrival.kind = static_cast<Kind>(4); break;
			case 3: bad.arrival.stage = Stage::None; break;
			case 4: bad.arrival.stage = static_cast<Stage>(6); break;
			case 5: bad.arrival.x = 0; break;
			case 6: bad.arrival.y = 17; break;
			case 7: bad.arrival.z = 4; break;
			case 8: bad.arrival.pendingCount = 0; break;
			case 9: bad.arrival.pendingCount = 257; break;
			case 10: bad.arrival.involvedMercs = 0; break;
			case 11: bad.arrival.uninvolvedMercs = 256; break;
			case 12: bad.arrival.nativeEnterSector = false; break;
			case 13: bad.arrival.finalDestination = true; break;
			case 14: bad.arrival.stage = Stage::Pending; break;
			case 15: bad.phase = CoopCampaignPhase::Tactical; break;
			case 16: bad.phase = CoopCampaignPhase::Transition; break;
			case 17: bad.gamePaused = false; break;
			case 18: bad.arrival.enemiesKnown = false; break;  // stock shows "?", so no number is sent
			case 19:  // the panel's counts belong to a prepared battle only
				bad.arrival.stage = Stage::Pending; bad.arrival.involvedMercs = bad.arrival.uninvolvedMercs = 0;
				bad.arrival.nativeEnterSector = bad.arrival.nativeRetreat = bad.arrival.nativePlacement = false;
				bad.arrival.enemies = 0; bad.arrival.enemiesKnown = false; break;
			case 20: bad.arrival.squad = 1; break;  // only a wilderness notice names a squad (S4c)
			case 21: bad.arrival.severalSquads = true; break;  // only a coordination question counts them (wall 2)
		}
		auto encoded = bytes;
		CHECK(!EncodeCoopCampaignStatus(bad, encoded) && encoded == bytes, "invalid native decision/clock combination cannot replace the observation");
	}
	auto text = BuildFullEngineCoopClientCampaignStatusText(&s, true);
	CHECK(std::wcsstr(text.arrival.data(), L"Battle at A10") && std::wcsstr(text.arrival.data(), L"2 pending") &&
		std::wcsstr(text.arrivalDetail.data(), L"4 involved, 6 uninvolved") && std::wcsstr(text.arrivalDetail.data(), L"deployment choice required"),
		"prepared battle text uses committed sector/counts and explicitly requires deployment");
	for (unsigned kind = 1; kind <= 3; ++kind)
		for (unsigned stage = 1; stage <= 5; ++stage)
		{
			auto candidate = s; auto& a = candidate.arrival;
			a = {}; a.decision = UINT64_MAX; a.kind = static_cast<Kind>(kind); a.stage = static_cast<Stage>(stage);
			a.x = a.y = 16; a.z = 3; a.pendingCount = 256;
			if (stage == 2) { a.involvedMercs = 256; a.nativeEnterSector = true; }
			const bool valid = kind == 3 || (stage != 2 && stage != 3);
			CHECK(EncodeCoopCampaignStatus(candidate, bytes) == valid, "only battles can be prepared or need militia reinforcement decisions");
			if (!valid) continue;
			CHECK(DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) && SameCoopCampaignStatus(candidate, out), "all supported decision kinds/stages roundtrip");
			text = BuildFullEngineCoopClientCampaignStatusText(&candidate, false);
			CHECK(std::wcsstr(text.arrival.data(), L"P16 (level 3)") && std::wcsstr(text.arrival.data(), L"18446744073709551615") &&
				text.arrivalDetail[0] && !text.arrival.back() && !text.arrivalDetail.back(), "maximum IDs/counts and native stages render within bounded text");
			if (stage == 3) CHECK(std::wcsstr(text.arrivalDetail.data(), L"militia reinforcement"), "reinforcement choice is distinguished from a pending world load");
		}
	// A wilderness notice names its squad for stock's text (S4c), in byte 111.
	{
		auto notice = s; auto& a = notice.arrival;
		a = {}; a.decision = 5; a.kind = Kind::WildernessNpc; a.stage = Stage::Pending; a.x = 9; a.y = 2; a.pendingCount = 1; a.squad = 19;
		CHECK(EncodeCoopCampaignStatus(notice, bytes) && bytes[111] == 19 && DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) &&
			SameCoopCampaignStatus(notice, out) && out.arrival.squad == 19, "a wilderness notice's squad roundtrips in byte 111");
		auto other = a; other.squad = 3;
		CHECK(!SameCoopCampaignArrival(a, other) && !ValidCoopCampaignArrivalReplacement(a, other, a.decision) &&
			ValidCoopCampaignArrivalReplacement(a, a, a.decision), "a decision cannot change the squad it names");
	}
	// The coordination question (wall 2) carries stock's wording: one or several
	// other squads in byte 74's bit 64, and bloodcats as their encounter code.
	{
		auto question = s; auto& a = question.arrival;
		a = {}; a.decision = 6; a.kind = Kind::CoordinateAttack; a.stage = Stage::Pending; a.x = 9; a.y = 2; a.pendingCount = 1;
		CHECK(EncodeCoopCampaignStatus(question, bytes) && bytes[74] == 0 && bytes[78] == 0, "one other squad and enemies need no flag");
		const auto one = a;
		a.severalSquads = true; a.encounterCode = CoopCampaignBloodcatLairCode;
		CHECK(EncodeCoopCampaignStatus(question, bytes) && bytes[74] == 64 && bytes[78] == 7 &&
			DecodeCoopCampaignStatus(bytes.data(), bytes.size(), out) && SameCoopCampaignStatus(question, out) &&
			out.arrival.severalSquads, "several squads and bloodcats roundtrip");
		CHECK(!SameCoopCampaignArrival(a, one) && !ValidCoopCampaignArrivalReplacement(one, a, one.decision) &&
			ValidCoopCampaignArrivalReplacement(a, a, a.decision), "a decision cannot change the question it asks");
		for (const bool squads : {true, false})
		{
			auto changed = a;
			if (squads) changed.severalSquads = false; else changed.encounterCode = 0;
			CHECK(ValidCoopCampaignArrival(changed) && !ValidCoopCampaignArrivalReplacement(a, changed, a.decision),
				"neither the number of squads nor the enemy changes under one decision");
		}
		for (std::uint8_t code : {std::uint8_t(1), std::uint8_t(6), std::uint8_t(8)})
		{
			auto bad = a; bad.encounterCode = code;
			CHECK(!ValidCoopCampaignArrival(bad), "the question names no other encounter");
		}
		auto notice = a; notice.kind = Kind::WildernessNpc; notice.severalSquads = false;
		CHECK(!ValidCoopCampaignArrival(notice), "a wilderness notice has no encounter");
	}
	s.arrival = {};
	text = BuildFullEngineCoopClientCampaignStatusText(&s, true);
	CHECK(!text.arrival[0] && !text.arrivalDetail[0], "resolved arrival erases old decision text");
	text = BuildFullEngineCoopClientCampaignStatusText(nullptr, false);
	CHECK(!text.arrival[0] && !text.arrivalDetail[0], "disconnect cannot retain a live-looking arrival");
}
void TestArrivalLedger()
{
	CoopCampaignStatusLedger ledger; const PeerIdentity ready[]{Peer(3)};
	auto clock = Sample(); clock.phase = CoopCampaignPhase::Strategic;
	CHECK(ledger.beginSession(1) && ledger.observe(clock, ready, 1), "arrival ledger begins with a paused campaign");
	const auto idle = ledger.value(); clock.arrival = Battle();
	CHECK(ledger.observe(clock, ready, 1) && ledger.value().revision > idle.revision &&
		ledger.value().timeControlRevision > idle.timeControlRevision, "arrival invalidates a delayed resume even when the clock was already paused");
	const auto prepared = ledger.value();
	CHECK(ledger.observe(clock, ready, 1) && SameCoopCampaignStatus(prepared, ledger.value()), "read-only repeated arrival coalesces");
	++clock.arrival.pendingCount;
	CHECK(ledger.observe(clock, ready, 1) && ledger.value().revision > prepared.revision, "additional queued decisions publish without pretending to be the front choice");
	clock.arrival.x = 11; const auto before = ledger.value();
	CHECK(!ledger.observe(clock, ready, 1) && SameCoopCampaignStatus(before, ledger.value()), "same decision cannot silently change sector");
	clock.arrival = {};
	CHECK(ledger.observe(clock, ready, 1) && ledger.value().timeControlRevision > before.timeControlRevision && !ledger.value().arrival.decision,
		"resolution clears the notice and invalidates all requests made during that decision");
	clock.arrival = Battle();
	CHECK(!ledger.observe(clock, ready, 1), "resolved decision cannot resurrect under a later status revision");
	++clock.arrival.decision;
	CHECK(ledger.observe(clock, ready, 1), "next native queue identity can be published");
	ledger.clear();
	CHECK(ledger.beginSession(2) && ledger.observe(clock, ready, 1), "new server session owns a new decision lineage");
}
void TestBattleNoticeObservation()
{
	auto status = Sample();
	status.battleNotice = {0x0807060504030201ull, CoopCampaignBattleNoticeKind::Defeated, 9, 1, 0};
	CoopCampaignStatusBytes bytes;
	CoopCampaignStatus decoded;
	for (unsigned kind = 1; kind <= 4; ++kind)
	{
		status.battleNotice.kind = static_cast<CoopCampaignBattleNoticeKind>(kind);
		CHECK(EncodeCoopCampaignStatus(status, bytes) && bytes[96] == 1 && bytes[103] == 8 && bytes[104] == kind &&
			bytes[105] == 9 && bytes[106] == 1 && !bytes[107] &&
			DecodeCoopCampaignStatus(bytes.data(), bytes.size(), decoded) && SameCoopCampaignStatus(status, decoded),
			"each native battle outcome roundtrips its exact opaque ID and public sector");
	}
	for (const unsigned at : {94u, 95u, 111u})
	{
		auto bad = bytes; bad[at] = 1; decoded = status;
		CHECK(!DecodeCoopCampaignStatus(bad.data(), bad.size(), decoded) && SameCoopCampaignStatus(status, decoded),
			"the arrival's enemies and squad beside the notice reject corruption with no arrival waiting");
	}
	status.battleNotice.sectorControlLost = true;
	CHECK(EncodeCoopCampaignStatus(status, bytes) && bytes[108] == 1 &&
		DecodeCoopCampaignStatus(bytes.data(), bytes.size(), decoded) && SameCoopCampaignStatus(status, decoded),
		"native contested town loss is visible alongside the exact battle outcome");
	for (unsigned badFlag = 2; badFlag <= 255; ++badFlag)
	{
		auto bad = bytes; bad[108] = static_cast<std::uint8_t>(badFlag);
		CHECK(!DecodeCoopCampaignStatus(bad.data(), bad.size(), decoded) && SameCoopCampaignStatus(status, decoded),
			"undefined sector loss flags cannot overwrite the committed public outcome");
	}
	{ auto bad = status; bad.battleNotice.z = 1;
		CHECK(!EncodeCoopCampaignStatus(bad, bytes), "surface control notice cannot claim an underground sector"); }
	{ auto empty = status; empty.battleNotice = {}; empty.battleNotice.sectorControlLost = true;
		CHECK(!EncodeCoopCampaignStatus(empty, bytes), "empty notice cannot retain an unacknowledged sector loss"); }
	for (unsigned fault = 0; fault != 13; ++fault)
	{
		auto bad = status;
		if (fault == 0) bad.battleNotice.id = 0;
		if (fault == 1) bad.battleNotice.kind = CoopCampaignBattleNoticeKind::None;
		if (fault == 2) bad.battleNotice.kind = static_cast<CoopCampaignBattleNoticeKind>(7);
		if (fault == 3) bad.battleNotice.x = 0;
		if (fault == 4) bad.battleNotice.x = 17;
		if (fault == 5) bad.battleNotice.y = 0;
		if (fault == 6) bad.battleNotice.y = 17;
		if (fault == 7) bad.battleNotice.z = 4;
		if (fault == 8) bad.phase = CoopCampaignPhase::Transition;
		if (fault == 9) bad.gamePaused = false;
		if (fault == 10) { bad.compressionActive = true; bad.compressionMode = 1; }
		if (fault == 11) bad.arrival = Battle();
		if (fault == 12) bad.surrenderOffer = 1;
		const auto saved = bytes;
		CHECK(!EncodeCoopCampaignStatus(bad, bytes) && bytes == saved, "battle notice exclusively owns a valid paused tactical hold");
	}
	CoopCampaignStatusLedger ledger; const PeerIdentity peers[] = {Peer(3), Peer(8)};
	CHECK(ledger.beginSession(11) && ledger.observe(status, peers, 2), "native battle notice published to ready players");
	const auto saved = ledger.value();
	CHECK(ledger.observe(status, peers, 2) && SameCoopCampaignStatus(saved, ledger.value()), "repeated notice does not churn revisions");
	for (unsigned fault = 0; fault != 5; ++fault)
	{
		auto bad = status;
		if (fault == 0) bad.battleNotice.kind = CoopCampaignBattleNoticeKind::Defeated;
		if (fault == 1) ++bad.battleNotice.x;
		if (fault == 2) ++bad.battleNotice.y;
		if (fault == 3) ++bad.battleNotice.z;
		if (fault == 4) bad.battleNotice.sectorControlLost = false;
		CHECK(!ledger.observe(bad, peers, 2) && SameCoopCampaignStatus(saved, ledger.value()), "same notice cannot change outcome or sector");
	}
	const auto notice = status.battleNotice; status.battleNotice = {}; status.phase = CoopCampaignPhase::Transition;
	CHECK(ledger.observe(status, peers, 2) && ledger.value().timeControlRevision > saved.timeControlRevision,
		"acknowledgement clears the public notice and invalidates requests while transition remains paused");
	status.phase = CoopCampaignPhase::Tactical; status.battleNotice = notice;
	CHECK(!ledger.observe(status, peers, 2), "retired notice cannot resurrect under newer revisions");
	++status.battleNotice.id;
	CHECK(ledger.observe(status, peers, 2), "later native notice has a fresh identity");
	ledger.clear(); CHECK(ledger.beginSession(12) && ledger.observe(status, peers, 2), "explicit new session resets notice lineage");
}

void TestMilitiaBattleNotice()
{
	auto status = Sample();
	status.phase = CoopCampaignPhase::Strategic; status.gamePaused = true;
	status.battleNotice = {0x21ull, CoopCampaignBattleNoticeKind::MilitiaHeld, 9, 2, 0, false, 3, 7};
	CoopCampaignStatusBytes bytes; CoopCampaignStatus decoded;
	CHECK(EncodeCoopCampaignStatus(status, bytes) && bytes[104] == 5 && bytes[105] == 9 && bytes[106] == 2 &&
		bytes[109] == 3 && bytes[110] == 7 && DecodeCoopCampaignStatus(bytes.data(), bytes.size(), decoded) &&
		SameCoopCampaignStatus(status, decoded), "a militia notice carries its sector and casualty counts on the map");
	status.battleNotice.kind = CoopCampaignBattleNoticeKind::MilitiaDefeated;
	CHECK(EncodeCoopCampaignStatus(status, bytes) && bytes[104] == 6, "a militia defeat roundtrips");
	{ auto withArrival = status; withArrival.arrival = {}; withArrival.arrival.decision = 4;
		withArrival.arrival.kind = CoopCampaignArrivalKind::WildernessNpc; withArrival.arrival.stage = CoopCampaignArrivalStage::Pending;
		withArrival.arrival.x = 10; withArrival.arrival.y = 1; withArrival.arrival.pendingCount = 1;
		CHECK(EncodeCoopCampaignStatus(withArrival, bytes), "a militia notice may precede further queued arrivals"); }
	for (unsigned fault = 0; fault != 7; ++fault)
	{
		auto bad = status;
		if (fault == 0) bad.phase = CoopCampaignPhase::Tactical;
		if (fault == 1) bad.battleNotice.z = 1;
		if (fault == 2) { bad.battleNotice.kind = CoopCampaignBattleNoticeKind::MilitiaHeld; bad.battleNotice.sectorControlLost = true; }
		if (fault == 3) bad.gamePaused = false;
		if (fault == 4) { bad.compressionActive = true; bad.compressionMode = 1; }
		if (fault == 5) { bad.phase = CoopCampaignPhase::Tactical; bad.battleNotice.kind = CoopCampaignBattleNoticeKind::Defeated; }
		if (fault == 6) { bad.battleNotice.kind = CoopCampaignBattleNoticeKind::None; bad.battleNotice.id = 0; bad.battleNotice.x = bad.battleNotice.y = 0; }
		CHECK(!EncodeCoopCampaignStatus(bad, bytes), "a militia notice is a paused map hold; counts belong to militia notices only");
	}
	{ auto lost = status; lost.battleNotice.sectorControlLost = true;
		CHECK(EncodeCoopCampaignStatus(lost, bytes) && bytes[108] == 1, "a militia defeat can include the lost town"); }
	{ auto held = status; held.battleNotice.kind = CoopCampaignBattleNoticeKind::MilitiaHeld; held.battleNotice.sectorControlLost = true;
		CHECK(!EncodeCoopCampaignStatus(held, bytes), "militia that held cannot have lost the sector"); }
	{ auto taken = status; taken.battleNotice = {0x31ull, CoopCampaignBattleNoticeKind::SectorLost, 10, 1, 0, true, 0, 0};
		CHECK(EncodeCoopCampaignStatus(taken, bytes) && bytes[104] == 7 && DecodeCoopCampaignStatus(bytes.data(), bytes.size(), decoded) &&
			SameCoopCampaignStatus(taken, decoded), "a lost town without a battle is a map notice");
		auto noLoss = taken; noLoss.battleNotice.sectorControlLost = false;
		auto counted = taken; counted.battleNotice.militiaLost = 1;
		auto tactical = taken; tactical.phase = CoopCampaignPhase::Tactical;
		CHECK(!EncodeCoopCampaignStatus(noLoss, bytes) && !EncodeCoopCampaignStatus(counted, bytes) && !EncodeCoopCampaignStatus(tactical, bytes),
			"a sector-lost notice always reports the loss, carries no counts and lives on the map"); }
	for (const auto kind : {CoopCampaignBattleNoticeKind::MercsKilled, CoopCampaignBattleNoticeKind::MercsCaptured})
	{
		auto mercs = status; mercs.battleNotice = {0x41ull, kind, 13, 4, 0, true, 2, 1};
		CHECK(EncodeCoopCampaignStatus(mercs, bytes) && bytes[104] == static_cast<unsigned>(kind) && bytes[109] == 2 && bytes[110] == 1 &&
			DecodeCoopCampaignStatus(bytes.data(), bytes.size(), decoded) && SameCoopCampaignStatus(mercs, decoded) && IsCoopCampaignMapNotice(kind),
			"the fate of unconscious mercs is a map notice, with the casualties and a lost town");
		auto tactical = mercs; tactical.phase = CoopCampaignPhase::Tactical;
		auto deep = mercs; deep.battleNotice.z = 1;
		CHECK(!EncodeCoopCampaignStatus(tactical, bytes) && !EncodeCoopCampaignStatus(deep, bytes), "it lives on the map, above ground");
	}
	{ auto unknown = status; unknown.battleNotice = {0x41ull, static_cast<CoopCampaignBattleNoticeKind>(10), 13, 4, 0, false, 0, 0};
		CHECK(!EncodeCoopCampaignStatus(unknown, bytes), "there is no tenth notice"); }
	(void)EncodeCoopCampaignStatus(status, bytes);
	auto corrupt = bytes; corrupt[111] = 1;
	CHECK(!DecodeCoopCampaignStatus(corrupt.data(), corrupt.size(), decoded), "byte 111 is only a wilderness notice's squad (S4c)");
}

void TestSurrenderObservation()
{
	auto status = Sample(); status.surrenderOffer = 0x0807060504030201ull;
	CoopCampaignStatusBytes bytes;
	CoopCampaignStatus decoded;
	CHECK(EncodeCoopCampaignStatus(status, bytes) && bytes[86] == 1 && bytes[93] == 8 && !bytes[94] && !bytes[95] &&
		DecodeCoopCampaignStatus(bytes.data(), bytes.size(), decoded) && SameCoopCampaignStatus(status, decoded),
		"exact native offer ID roundtrips with no private speaker pointer");
	for (unsigned fault = 0; fault != 4; ++fault)
	{
		auto bad = status;
		if (fault == 0) bad.phase = CoopCampaignPhase::Strategic;
		if (fault == 1) bad.gamePaused = false;
		if (fault == 2) { bad.compressionMode = 1; bad.compressionActive = true; }
		if (fault == 3) bad.arrival = Battle();
		auto unchanged = bytes;
		CHECK(!EncodeCoopCampaignStatus(bad, bytes) && bytes == unchanged, "surrender must own a paused tactical hold exclusively");
	}
	CoopCampaignStatusLedger ledger; const PeerIdentity ready[] = {Peer(3)};
	CHECK(ledger.beginSession(11) && ledger.observe(status, ready, 1), "offer observed in current server session");
	const auto control = ledger.value().timeControlRevision;
	status.surrenderOffer = 0;
	CHECK(ledger.observe(status, ready, 1) && ledger.value().timeControlRevision > control, "answer advances shared control lineage");
	status.surrenderOffer = 0x0807060504030201ull;
	CHECK(!ledger.observe(status, ready, 1), "completed native offer cannot resurrect");
	++status.surrenderOffer;
	CHECK(ledger.observe(status, ready, 1), "next native offer has a new identity");
}

}
int main() { TestBattleNoticeObservation(); TestMilitiaBattleNotice();  TestCodec(); TestPlayerPause(); TestIdlePlayer(); TestNpcQuestion(); TestSecuredSector(); TestSurrenderObservation(); TestLedger(); TestText(); TestArrivalCodecAndText(); TestArrivalLedger(); return failures ? 1 : 0; }
