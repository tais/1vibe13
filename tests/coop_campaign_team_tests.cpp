#include "Multiplayer/CoopCampaignTeam.h"
#include <cstdio>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
CoopCampaignTeam Fixture()
{
	CoopCampaignTeam value;
	value.sessionEpoch = 0x0102030405060708ull; value.revision = 9; value.available = true; value.memberCount = 3;
	auto& a = value.members[0];
	a.actor = {0, 0x11223344}; a.profile = 255; a.assignment = -128; a.x = 9; a.y = 1; a.z = 0;
	a.life = 100; a.lifeMax = 100; a.asleep = true; a.sleepChangeable = true; a.timedContract = true;
	a.contractSortTimed = true; a.contractEnd = 10080; a.contractDays = 7;
	a.aimMerc = true; a.salary = {1000, 0x12345, 0x7FFFFFFF};
	a.epc = true; a.assignMenu = 0x02A5; a.trainable = 0x0155;
	a.militiaRefusal = CoopCampaignMilitiaRefusal::Full; a.militiaValue = 1; a.militiaFee = 0x12345678;
	a.breath = 77; a.condition = CoopCampaignMostCondition; a.involved = true;
	value.squadSize = 6; value.squadLines = 3; value.squadCount[0] = 4; value.squadCount[2] = 2;
	a.squadJoin[0] = CoopCampaignSquadJoin::AlreadyIn; a.squadJoin[1] = CoopCampaignSquadJoin::Can;
	a.squadJoin[2] = CoopCampaignSquadJoin::Full;
	auto& b = value.members[1];
	b.actor = {263, 13}; b.profile = 3; b.assignment = 127; b.x = 16; b.y = 16; b.z = 13;
	b.destinationX = 13; b.destinationY = 4; b.destinationFromPath = true; b.betweenSectors = true;
	b.vehicle = 7; b.vehicleType = 2; b.facility = true; b.assignmentDone = true; b.powLocationKnown = true;
	b.vehicleActor = true; b.tacticalVehicle = true; b.vehiclePassengers = true; b.contractEnd = -5; b.contractDays = 10000; b.progress = 65535; b.progressMax = 1;
	auto& c = value.members[2];
	c.actor = {65534, 99}; c.profile = 0; c.assignment = 0; c.life = 0; c.lifeMax = 255;
	return value;
}
void Protocol()
{
	auto original = Fixture(); CoopCampaignTeamBytes bytes; std::size_t size = 0;
	CHECK(EncodeCoopCampaignTeam(original, bytes, size) && size == 80 + 3 * 74, "bounded team fixture encodes");
	CHECK(bytes[0] == 'J' && bytes[2] == 'T' && bytes[3] == 'M' && bytes[4] == static_cast<std::uint8_t>(CurrentProtocolVersion) &&
		bytes[5] == static_cast<std::uint8_t>(CurrentProtocolVersion >> 8) && bytes[6] == 1 && bytes[7] == 1 &&
		bytes[8] == 8 && bytes[15] == 1 && bytes[24] == 3 && bytes[80] == 0 && bytes[82] == 0x44 && bytes[85] == 0x11 &&
		bytes[86] == 255 && bytes[88] == 0 && bytes[89] == (1 | 2 | 16) && bytes[99] == (2 | 8 | 32 | 64) && bytes[100] == 0x60 &&
		bytes[101] == 0x27 && bytes[110] == 0xa5 && bytes[111] == 0x02 && bytes[112] == 0xe8 && bytes[113] == 0x03 && bytes[115] == 0 && bytes[116] == 0x45 &&
		bytes[118] == 0x01 && bytes[120] == 0xff && bytes[123] == 0x7f && bytes[124] == 0x55 && bytes[125] == 1 && bytes[126] == 6 && bytes[127] == 1 &&
		bytes[152] == 77 && bytes[153] == 8 &&
		bytes[154] == 7 && bytes[155] == 1 && bytes[162] == 255 && bytes[163] == (4 | 8 | 32 | 64 | 128) && bytes[166] == 13 &&
		bytes[173] == (1 | 4 | 16) && bytes[174] == 0xfb && bytes[177] == 0xff && bytes[178] == 0x10 && bytes[179] == 0x27 &&
		bytes[180] == 0xff && bytes[182] == 1 && bytes[186] == 0 && bytes[226] == 0 && bytes[227] == 0 &&
		bytes[228] == 0xfe && bytes[229] == 0xff && bytes[236] == 128,
		"explicit little-endian vector, flag bits and signed endpoints");
	CHECK(bytes[26] == 6 && bytes[27] == 3 && bytes[32] == 4 && bytes[33] == 0 && bytes[34] == 2 && bytes[71] == 0 &&
		bytes[80 + 48] == (CoopCampaignSquadJoin::AlreadyIn | (CoopCampaignSquadJoin::Can << 4)) &&
		bytes[80 + 49] == CoopCampaignSquadJoin::Full && bytes[80 + 50] == 0 && bytes[154 + 48] == 0,
		"the squad box: size, lines and headcounts in the header, two squads a byte per merc");
	CHECK(bytes[80 + 46] == CoopCampaignMilitiaRefusal::Full && bytes[80 + 47] == 1 && bytes[80 + 68] == 0x78 &&
		bytes[80 + 69] == 0x56 && bytes[80 + 70] == 0x34 && bytes[80 + 71] == 0x12 && bytes[154 + 46] == 0 &&
		bytes[154 + 68] == 0, "the militia box: reason, number and the fee little-endian per merc (S2e)");
	CoopCampaignTeam decoded;
	CHECK(DecodeCoopCampaignTeam(bytes.data(), size, decoded) && SameCoopCampaignTeam(original, decoded), "round trip exact identities and all fields");
	for (std::size_t length = 0; length < size; ++length)
		CHECK(!DecodeCoopCampaignTeam(bytes.data(), length, decoded) && SameCoopCampaignTeam(original, decoded), "every truncation preserves output");
	CHECK(!DecodeCoopCampaignTeam(nullptr, size, decoded) && !DecodeCoopCampaignTeam(bytes.data(), size + 1, decoded) &&
		!DecodeCoopCampaignTeam(bytes.data(), bytes.size() + 1, decoded), "null, trailing data and oversized wire rejected");
	for (const std::size_t offset : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 26u, 27u, 28u, 31u, 33u, 71u, 72u, 79u, 99u, 111u, 123u,
		125u, 126u, 151u, 152u, 153u, 173u, 184u, 186u, 198u, 200u, 201u, 202u, 222u})
	{
		auto bad = bytes; bad[offset] ^= 0x80;
		CHECK(!DecodeCoopCampaignTeam(bad.data(), size, decoded) && SameCoopCampaignTeam(original, decoded),
			"wrong header/version or nonzero reserved bytes rejected transactionally");
	}
	for (unsigned fault = 0; fault < 41; ++fault)
	{
		auto bad = original;
		switch (fault)
		{
		case 0: bad.sessionEpoch = 0; break;
		case 1: bad.revision = 0; break;
		case 2: bad.available = false; break;
		case 3: bad.memberCount = 261; break;
		case 4: bad.members[0].actor = {}; break;
		case 5: bad.members[1].actor.slot = 0; break;
		case 6: bad.members[0].x = 17; break;
		case 7: bad.members[0].y = 0; break;
		case 8: bad.members[1].z = 14; break;
		case 9: bad.members[1].destinationY = 0; break;
		case 10: bad.members[2].destinationFromPath = true; break;
		case 11: bad.members[2].vehicleType = 1; break;
		case 12: bad.members[1].contractDays = 10001; break;
		case 13: bad.members[2].destinationX = 17; bad.members[2].destinationY = 1; break;
		case 14: bad.members[2].salary[0] = 1; break;           // a price only for AIM mercs
		case 15: bad.members[0].vehiclePassengers = true; break; // passengers only in a vehicle
		case 16: bad.members[0].salary[1] = 0x80000000u; break;  // stock compares prices as INT32
		case 17: bad.members[0].assignMenu = CoopCampaignAssignMenu::All + 1; break;
		case 18: bad.members[0].trainable = CoopCampaignAllTrainableStats + 1; break;
		case 19: bad.members[1].assignMenu = CoopCampaignAssignMenu::Patient; break;  // a vehicle has no menu
		case 20: bad.members[2].trainable = 1; break;                                  // nor have the dead
		case 21: bad.squadLines = 0; break;                                            // a size needs its lines
		case 22: bad.squadSize = CoopCampaignMostSquadSize + 1; break;
		case 23: bad.squadLines = CoopCampaignSquads + 1; break;
		case 24: bad.squadCount[5] = CoopCampaignMostSquadSize + 1; break;
		case 25: bad.members[0].squadJoin[3] = CoopCampaignSquadJoin::Can; break;      // past the listed squads
		case 26: bad.members[0].squadJoin[0] = CoopCampaignSquadJoin::Can + 1; break;
		case 27: bad.members[1].squadJoin[0] = CoopCampaignSquadJoin::Can; break;      // a vehicle has no squad box
		case 28: bad.members[2].squadJoin[1] = CoopCampaignSquadJoin::Cannot; break;   // nor have the dead
		case 29: bad.available = false; bad.memberCount = 0; bad.squadCount = {}; break;  // no squads unavailable
		case 30: bad.available = false; bad.memberCount = 0; bad.squadSize = 0; bad.squadLines = 0; break;  // nor counts
		case 31: bad.members[0].militiaRefusal = CoopCampaignMilitiaRefusal::Trainers + 1; break;
		case 32: bad.members[0].militiaRefusal = CoopCampaignMilitiaRefusal::Loyalty; break;  // its message prints no number
		case 33: bad.members[0].militiaFee = 0x80000000u; break;                               // stock's fees are INT32
		case 34: bad.members[0].assignMenu &= ~CoopCampaignAssignMenu::TrainMilitiaBasic; break;  // no reason without the basic check
		case 35: bad.members[0].assignMenu = (bad.members[0].assignMenu & ~CoopCampaignAssignMenu::TrainMilitiaBasic) |
			CoopCampaignAssignMenu::TrainMilitia; bad.members[0].militiaRefusal = 0; bad.members[0].militiaValue = 0;
			bad.members[0].militiaFee = 0; break;                                              // the full check includes the basic
		case 36: bad.members[1].militiaFee = 1; break;                                        // a vehicle has no militia box
		case 37: bad.members[0].breath = 101; break;                                           // stock's breath runs 0-100
		case 38: bad.members[0].condition = CoopCampaignMostCondition + 1; break;
		case 39: bad.members[1].involved = true; break;    // a vehicle is never in the battle (nor between sectors)
		case 40: bad.members[2].involved = true; break;    // nor is a merc without a sector
		}
		auto untouched = bytes; std::size_t untouchedSize = 999;
		CHECK(!EncodeCoopCampaignTeam(bad, untouched, untouchedSize) && untouched == bytes && untouchedSize == 999,
			"invalid native projections cannot alter encoded output");
	}
	{
		auto bad = bytes; bad[24] = 255; bad[25] = 255;
		CHECK(!DecodeCoopCampaignTeam(bad.data(), size, decoded), "the wire count is checked before record access");
	}
	for (std::size_t at = 0; at < size; ++at)
		for (unsigned bit = 0; bit < 8; ++bit)
		{
			auto changed = bytes; changed[at] ^= static_cast<std::uint8_t>(1u << bit);
			auto output = original;
			if (DecodeCoopCampaignTeam(changed.data(), size, output))
			{
				CoopCampaignTeamBytes canonical; std::size_t canonicalSize = 0;
				CHECK(EncodeCoopCampaignTeam(output, canonical, canonicalSize) && canonicalSize == size && canonical == changed,
					"every accepted single-bit mutation has one canonical representation");
			}
			else CHECK(SameCoopCampaignTeam(output, original), "every rejected single-bit mutation preserves output");
		}
	CoopCampaignTeam maximum; maximum.sessionEpoch = 1; maximum.revision = 1; maximum.available = true;
	maximum.memberCount = 260;
	for (unsigned i = 0; i < maximum.members.size(); ++i) maximum.members[i].actor = {static_cast<std::uint16_t>(i), i + 1};
	CHECK(EncodeCoopCampaignTeam(maximum, bytes, size) && size == MaximumCoopCampaignTeamWireSize && size == 19320 &&
		DecodeCoopCampaignTeam(bytes.data(), size, decoded) && SameCoopCampaignTeam(maximum, decoded),
		"all 254 mercenaries and six vehicle actors fit below transport capacity");
	const auto fullBytes = bytes; const auto fullSize = size;
	maximum.memberCount = 261;
	CHECK(!EncodeCoopCampaignTeam(maximum, bytes, size) && bytes == fullBytes && size == fullSize,
		"261 members reject before reading beyond the native-sized array and preserve encoded output");
	maximum.memberCount = 260;
	std::array<std::uint8_t, MaximumCoopCampaignTeamWireSize + CoopCampaignTeamMemberWireSize> extended{};
	std::copy(fullBytes.begin(), fullBytes.end(), extended.begin());
	extended[24] = 5; extended[25] = 1;                          // 261 records
	extended[fullSize] = 4; extended[fullSize + 1] = 1;          // actor slot 260
	extended[fullSize + 2] = 5; extended[fullSize + 3] = 1;      // incarnation 261
	extended[fullSize + 8] = 128;
	CHECK(!DecodeCoopCampaignTeam(extended.data(), extended.size(), decoded) && SameCoopCampaignTeam(maximum, decoded),
		"a complete 261-record packet still exceeds native capacity");
	maximum = {}; maximum.sessionEpoch = 1; maximum.revision = 2;
	CHECK(EncodeCoopCampaignTeam(maximum, bytes, size) && size == 80 && DecodeCoopCampaignTeam(bytes.data(), size, decoded) &&
		!decoded.available && !decoded.memberCount, "unavailable explicitly clears every old record");
	const auto fixture = Fixture();
	CHECK(FindCoopCampaignTeamMember(fixture, {263, 13}) == &fixture.members[1] && !FindCoopCampaignTeamMember(fixture, {263, 14}),
		"members are found by exact identity");
}
void Ledger()
{
	CoopCampaignTeamLedger ledger;
	CHECK(!ledger.observe(Fixture()) && !ledger.beginSession(0) && ledger.beginSession(77) && !ledger.beginSession(88), "session lifecycle is explicit");
	auto value = Fixture();
	CHECK(ledger.observe(value) && ledger.value().sessionEpoch == 77 && ledger.value().revision == 1, "ledger owns stamps");
	CHECK(ledger.observe(value) && ledger.value().revision == 1, "unchanged captures coalesce");
	value.members[0].asleep = false;
	CHECK(ledger.observe(value) && ledger.value().revision == 2, "a changed column is a new revision");
	++value.members[0].actor.incarnation;
	CHECK(ledger.observe(value) && ledger.value().revision == 3, "slot reuse changes identity and revision");
	auto invalid = value; invalid.members[1].actor.slot = 0;
	CHECK(!ledger.observe(invalid) && ledger.value().revision == 3 && ledger.value().available, "invalid capture cannot replace coherent data");
	CHECK(ledger.observe({}) && !ledger.value().available && ledger.value().revision == 4 && !ledger.value().memberCount,
		"explicit transition/unavailable is a new full replacement");
	CHECK(ledger.observe(value) && ledger.value().revision == 5, "recovery cannot reuse pre-transition revision");
	value.members[0].assignMenu ^= CoopCampaignAssignMenu::Doctor;
	CHECK(ledger.observe(value) && ledger.value().revision == 6, "a changed menu check is a new revision");
	value.members[0].trainable ^= 1;
	value.members[0].epc = false;
	CHECK(ledger.observe(value) && ledger.value().revision == 7, "changed stats and box kind are a new revision");
	value.members[0].squadJoin[1] = CoopCampaignSquadJoin::Full;
	CHECK(ledger.observe(value) && ledger.value().revision == 8, "a changed squad result is a new revision");
	++value.squadCount[2];
	CHECK(ledger.observe(value) && ledger.value().revision == 9, "a changed squad headcount is a new revision");
	value.members[0].militiaFee = 750;
	CHECK(ledger.observe(value) && ledger.value().revision == 10, "a changed militia fee is a new revision");
	value.members[0].militiaRefusal = CoopCampaignMilitiaRefusal::Trainers; value.members[0].militiaValue = 2;
	CHECK(ledger.observe(value) && ledger.value().revision == 11, "a changed militia reason is a new revision");
	ledger.clear(); CHECK(ledger.beginSession(99) && ledger.observe(value) && ledger.value().revision == 1, "new session starts a fresh lineage");
}
}
int main() { Protocol(); Ledger(); return failures ? 1 : 0; }
