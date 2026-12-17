#include "Multiplayer/CoopCampaignMap.h"
#include <cstdio>
#include <vector>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
CoopCampaignMap Fixture()
{
	CoopCampaignMap value;
	value.sessionEpoch = 0x0102030405060708ull; value.revision = 9; value.available = true;
	value.anyMilitia = true; value.militiaTraining = true;
	value.militia[CoopCampaignMapSector(13, 4)] = {7, 3, 0xFFFF};
	value.militia[0] = {1, 0, 0};
	value.militia[255] = {0, 0, 2};
	return value;
}
void Protocol()
{
	CHECK(CoopCampaignMapSector(1, 1) == 0 && CoopCampaignMapSector(13, 4) == 60 && CoopCampaignMapSector(16, 16) == 255,
		"stock's SECTOR numbering");
	const auto original = Fixture(); CoopCampaignMapBytes bytes{}; std::size_t size = 0;
	CHECK(EncodeCoopCampaignMap(original, bytes, size) && size == 1572 && size == MaximumCoopCampaignMapWireSize,
		"the available record is 1,572 bytes");
	bool reserved = true;
	for (std::size_t at = 24; at < 32; ++at) reserved = reserved && bytes[at] == 0;
	CHECK(bytes[0] == 'J' && bytes[1] == '2' && bytes[2] == 'M' && bytes[3] == 'P' &&
		bytes[4] == static_cast<std::uint8_t>(CurrentProtocolVersion) &&
		bytes[5] == static_cast<std::uint8_t>(CurrentProtocolVersion >> 8) && bytes[6] == 1 && bytes[7] == 1 &&
		bytes[8] == 0x08 && bytes[15] == 0x01 && bytes[16] == 9 && bytes[17] == 0 && reserved &&
		bytes[32] == 3 && bytes[33] == 0 && bytes[34] == 0 && bytes[35] == 0 &&
		bytes[396] == 7 && bytes[397] == 0 && bytes[398] == 3 && bytes[399] == 0 && bytes[400] == 0xFF && bytes[401] == 0xFF &&
		bytes[36] == 1 && bytes[37] == 0 && bytes[1570] == 2 && bytes[1571] == 0,
		"the militia section: stock's two flags, then green, regular and elite per sector little-endian");
	CoopCampaignMap decoded;
	CHECK(DecodeCoopCampaignMap(bytes.data(), size, decoded) && SameCoopCampaignMap(original, decoded),
		"round trip exact stamps, flags and every count");
	for (std::size_t length = 0; length < size; ++length)
		CHECK(!DecodeCoopCampaignMap(bytes.data(), length, decoded) && SameCoopCampaignMap(original, decoded),
			"every truncation preserves output");
	CHECK(!DecodeCoopCampaignMap(nullptr, size, decoded) && !DecodeCoopCampaignMap(bytes.data(), size + 1, decoded) &&
		SameCoopCampaignMap(original, decoded), "null and trailing data rejected");
	for (const std::size_t offset : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 24u, 25u, 27u, 28u, 31u, 32u, 33u, 35u})
	{
		auto bad = bytes; bad[offset] ^= 0x80;
		CHECK(!DecodeCoopCampaignMap(bad.data(), size, decoded) && SameCoopCampaignMap(original, decoded),
			"wrong header, version, reserved bytes or flag bits rejected transactionally");
	}
	for (std::size_t at = 0; at < size; ++at)
		for (unsigned bit = 0; bit < 8; ++bit)
		{
			auto changed = bytes; changed[at] ^= static_cast<std::uint8_t>(1u << bit);
			auto output = original;
			if (DecodeCoopCampaignMap(changed.data(), size, output))
			{
				CoopCampaignMapBytes canonical{}; std::size_t canonicalSize = 0;
				CHECK(EncodeCoopCampaignMap(output, canonical, canonicalSize) && canonicalSize == size && canonical == changed,
					"every accepted single-bit mutation has one canonical representation");
			}
			else CHECK(SameCoopCampaignMap(output, original), "every rejected single-bit mutation preserves output");
		}
	// Unavailable: the 32-byte header alone.
	CoopCampaignMap unavailable; unavailable.sessionEpoch = 1; unavailable.revision = 2;
	CoopCampaignMapBytes empty{}; std::size_t emptySize = 0;
	CHECK(EncodeCoopCampaignMap(unavailable, empty, emptySize) && emptySize == 32 && empty[7] == 0 &&
		DecodeCoopCampaignMap(empty.data(), emptySize, decoded) && SameCoopCampaignMap(unavailable, decoded) &&
		!decoded.available && !decoded.anyMilitia && decoded.militia[60][2] == 0,
		"unavailable is the header alone and clears every old count");
	{
		// An exact 32-byte buffer: nothing past it is read.
		const std::vector<std::uint8_t> exact(empty.begin(), empty.begin() + 32);
		CoopCampaignMap fromExact = original;
		CHECK(DecodeCoopCampaignMap(exact.data(), exact.size(), fromExact) && SameCoopCampaignMap(unavailable, fromExact),
			"an unavailable record decodes from exactly its 32 bytes");
	}
	decoded = original;
	CHECK(!DecodeCoopCampaignMap(empty.data(), 1572, decoded) && SameCoopCampaignMap(original, decoded),
		"unavailable with the militia section rejected");
	CHECK(!DecodeCoopCampaignMap(bytes.data(), 32, decoded) && SameCoopCampaignMap(original, decoded),
		"available without the militia section rejected");
	CHECK(!DecodeCoopCampaignMap(empty.data(), emptySize + 1, decoded) && SameCoopCampaignMap(original, decoded),
		"unavailable with trailing data rejected");
	{
		auto bad = empty; bad[24] = 1;
		CHECK(!DecodeCoopCampaignMap(bad.data(), emptySize, decoded) && SameCoopCampaignMap(original, decoded),
			"unavailable with a reserved byte set rejected");
	}
	for (unsigned fault = 0; fault < 5; ++fault)
	{
		auto bad = original;
		switch (fault)
		{
		case 0: bad.sessionEpoch = 0; break;
		case 1: bad.revision = 0; break;
		case 2: bad = unavailable; bad.anyMilitia = true; break;
		case 3: bad = unavailable; bad.militiaTraining = true; break;
		case 4: bad = unavailable; bad.militia[17][1] = 1; break;
		}
		auto untouched = bytes; std::size_t untouchedSize = 999;
		CHECK(!ValidCoopCampaignMap(bad) && !EncodeCoopCampaignMap(bad, untouched, untouchedSize) && untouched == bytes &&
			untouchedSize == 999, "invalid projections cannot alter encoded output");
	}
	{
		auto counts = original; counts.anyMilitia = false;
		auto flag = original; flag.militia = {};
		CHECK(ValidCoopCampaignMap(counts) && ValidCoopCampaignMap(flag) &&
			EncodeCoopCampaignMap(counts, empty, emptySize) && DecodeCoopCampaignMap(empty.data(), emptySize, decoded) &&
			SameCoopCampaignMap(counts, decoded) && EncodeCoopCampaignMap(flag, empty, emptySize) &&
			DecodeCoopCampaignMap(empty.data(), emptySize, decoded) && SameCoopCampaignMap(flag, decoded),
			"no cross-check between stock's flag and the counts");
	}
}
void Ledger()
{
	CoopCampaignMapLedger ledger;
	CHECK(!ledger.observe(Fixture()) && !ledger.beginSession(0) && ledger.beginSession(77) && !ledger.beginSession(88),
		"session lifecycle is explicit");
	auto value = Fixture();
	CHECK(ledger.observe(value) && ledger.value().sessionEpoch == 77 && ledger.value().revision == 1, "ledger owns stamps");
	CHECK(ledger.observe(value) && ledger.value().revision == 1, "unchanged captures coalesce");
	++value.militia[CoopCampaignMapSector(13, 4)][0];
	CHECK(ledger.observe(value) && ledger.value().revision == 2, "a changed count is a new revision");
	value.militiaTraining = false;
	CHECK(ledger.observe(value) && ledger.value().revision == 3, "a changed flag is a new revision");
	auto invalid = CoopCampaignMap{}; invalid.anyMilitia = true;
	CHECK(!ledger.observe(invalid) && ledger.value().revision == 3 && ledger.value().available,
		"invalid capture cannot replace coherent data");
	CHECK(ledger.observe({}) && !ledger.value().available && ledger.value().revision == 4,
		"explicit unavailable is a new full replacement");
	CHECK(ledger.observe(value) && ledger.value().revision == 5, "recovery cannot reuse pre-transition revision");
	const_cast<CoopCampaignMap&>(ledger.value()).revision = UINT64_MAX;
	auto changed = value; changed.anyMilitia = false;
	CHECK(!ledger.observe(changed) && ledger.value().anyMilitia && ledger.value().revision == UINT64_MAX,
		"the last revision cannot wrap");
	CHECK(ledger.observe(value) && ledger.value().revision == UINT64_MAX, "the same content still coalesces there");
	ledger.clear();
	CHECK(!ledger.value().sessionEpoch && !ledger.observe(value) && ledger.beginSession(99) && ledger.observe(value) &&
		ledger.value().revision == 1, "new session starts a fresh lineage");
}
}
int main() { Protocol(); Ledger(); return failures ? 1 : 0; }
