#include "CoopExitGrids.h"
#include <cstdio>
#include <memory>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

static_assert(MaximumCoopExitGridsWireSize == 49200, "48-byte header and 4096 exits of 12 bytes");
static_assert(MaximumCoopExitGridsWireSize < 65536, "the record fits the public message ceiling");

// A10 after GOTO_HIDEOUT: the map's own exit plus the hideout trapdoor.
void FillA10(CoopExitGrids& value)
{
	ResetCoopExitGrids(value);
	value.sessionEpoch = 7; value.revision = 3; value.loaded = true; value.worldGeneration = 4;
	value.sectorX = 10; value.sectorY = 1; value.sectorZ = 0; value.columns = 160; value.rows = 160;
	value.count = 2;
	value.entries[0] = {7887, 12722, 10, 1, 1};
	value.entries[1] = {20000, -1, 11, 1, 0};
}

std::uint64_t Get(const CoopExitGridsBytes& bytes, std::size_t at, unsigned count)
{
	std::uint64_t number = 0;
	for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
	return number;
}

void Codec(CoopExitGrids& value, CoopExitGrids& decoded, CoopExitGridsBytes& bytes)
{
	FillA10(value);
	std::size_t size = 0;
	CHECK(EncodeCoopExitGrids(value, bytes, size) && size == 72, "a loaded table is 48 + 12 bytes per exit");
	CHECK(bytes[0] == 'J' && bytes[1] == '2' && bytes[2] == 'X' && bytes[3] == 'G' &&
		Get(bytes, 4, 2) == CurrentProtocolVersion && bytes[6] == 1 && bytes[7] == 1 &&
		Get(bytes, 8, 8) == 7 && Get(bytes, 16, 8) == 3 && Get(bytes, 24, 8) == 4 &&
		Get(bytes, 32, 2) == 10 && Get(bytes, 34, 2) == 1 && bytes[36] == 0 && bytes[37] == 0 &&
		Get(bytes, 38, 2) == 160 && Get(bytes, 40, 2) == 160 && Get(bytes, 42, 2) == 2 && Get(bytes, 44, 4) == 0,
		"fixed little-endian header");
	CHECK(Get(bytes, 48, 4) == 7887 && Get(bytes, 52, 4) == 12722 && bytes[56] == 10 && bytes[57] == 1 &&
		bytes[58] == 1 && bytes[59] == 0 && Get(bytes, 60, 4) == 20000 && Get(bytes, 64, 4) == 0xFFFFFFFFu &&
		bytes[68] == 11 && bytes[69] == 1 && bytes[70] == 0 && bytes[71] == 0,
		"each exit is grid, destination grid, destination sector and a pad");
	CHECK(DecodeCoopExitGrids(bytes.data(), size, decoded) && SameCoopExitGridsContent(value, decoded) &&
		decoded.sessionEpoch == 7 && decoded.revision == 3 && decoded.entries[1].destinationGrid == -1,
		"a loaded table round-trips");

	ResetCoopExitGrids(value); value.sessionEpoch = 7; value.revision = 1;
	CHECK(EncodeCoopExitGrids(value, bytes, size) && size == 48 && bytes[7] == 0 &&
		DecodeCoopExitGrids(bytes.data(), size, decoded) && !decoded.loaded && decoded.revision == 1,
		"no world loaded: the header alone");

	FillA10(value); value.unavailable = true; value.count = 0; value.entries[0] = {}; value.entries[1] = {};
	CHECK(EncodeCoopExitGrids(value, bytes, size) && size == 48 && bytes[7] == 3 &&
		DecodeCoopExitGrids(bytes.data(), size, decoded) && decoded.loaded && decoded.unavailable,
		"an unavailable table names its world and carries no exits");

	FillA10(value);
	value.count = static_cast<std::uint16_t>(MaximumCoopExitGrids);
	for (std::size_t i = 0; i < MaximumCoopExitGrids; ++i)
		value.entries[i] = {static_cast<std::int32_t>(i * 6), 100, 1, 2, 3};
	CHECK(EncodeCoopExitGrids(value, bytes, size) && size == MaximumCoopExitGridsWireSize &&
		DecodeCoopExitGrids(bytes.data(), size, decoded) && SameCoopExitGridsContent(value, decoded),
		"the largest table round-trips at 49200 bytes");
}

void Invalid(CoopExitGrids& value, CoopExitGrids& decoded, CoopExitGridsBytes& bytes)
{
	std::size_t size = 0;
	const auto refused = [&](const char* message) { CHECK(!EncodeCoopExitGrids(value, bytes, size), message); };
	FillA10(value); value.sessionEpoch = 0; refused("no session epoch");
	FillA10(value); value.revision = 0; refused("no revision");
	FillA10(value); value.entries[1].grid = 7887; refused("a duplicate exit grid");
	FillA10(value); value.entries[0].grid = 30000; refused("exits out of order");
	FillA10(value); value.entries[1].grid = 160 * 160; refused("an exit outside the world");
	FillA10(value); value.entries[0].grid = -1; refused("a negative exit grid");
	FillA10(value); value.entries[2] = {5, 0, 0, 0, 0}; refused("a stray exit past the count");
	FillA10(value); value.unavailable = true; refused("an unavailable table with exits");
	FillA10(value); value.worldGeneration = 0; refused("a loaded world without a generation");
	FillA10(value); value.columns = 2001; refused("a world wider than the snapshot allows");
	FillA10(value); value.rows = 0; refused("a world without rows");
	ResetCoopExitGrids(value); value.sessionEpoch = 7; value.revision = 1; value.sectorX = 3;
	refused("no world loaded but a sector named");

	FillA10(value);
	CHECK(EncodeCoopExitGrids(value, bytes, size), "the A10 table encodes");
	const auto rejected = [&](std::size_t at, std::uint8_t byte, const char* message) {
		CoopExitGridsBytes copy = bytes;
		copy[at] = byte;
		CHECK(!DecodeCoopExitGrids(copy.data(), size, decoded), message);
	};
	rejected(2, 'C', "another record's magic");
	rejected(4, static_cast<std::uint8_t>(CurrentProtocolVersion + 1), "another protocol version");
	rejected(6, 2, "an unknown kind");
	rejected(7, 5, "an unknown flag");
	rejected(37, 1, "the reserved sector byte");
	rejected(46, 1, "the reserved header tail");
	rejected(59, 1, "an exit's pad");
	rejected(42, 3, "a count the size does not carry");
	CHECK(!DecodeCoopExitGrids(bytes.data(), size - 1, decoded), "a cut record");
	CHECK(!DecodeCoopExitGrids(bytes.data(), size + 12, decoded), "a size past the count");
	CHECK(!DecodeCoopExitGrids(bytes.data(), 47, decoded), "less than a header");
	CHECK(!DecodeCoopExitGrids(nullptr, size, decoded), "no bytes");
	CHECK(!DecodeCoopExitGrids(bytes.data(), MaximumCoopExitGridsWireSize + 12, decoded), "past the largest table");
}

void Binding(CoopExitGrids& value)
{
	FillA10(value);
	CHECK(CoopExitGridsBoundTo(value, 7, 4, 10, 1, 0, 160, 160), "the record binds to its own world");
	CHECK(!CoopExitGridsBoundTo(value, 8, 4, 10, 1, 0, 160, 160), "another session");
	CHECK(!CoopExitGridsBoundTo(value, 7, 5, 10, 1, 0, 160, 160), "another world generation");
	CHECK(!CoopExitGridsBoundTo(value, 7, 4, 11, 1, 0, 160, 160), "another sector x");
	CHECK(!CoopExitGridsBoundTo(value, 7, 4, 10, 2, 0, 160, 160), "another sector y");
	CHECK(!CoopExitGridsBoundTo(value, 7, 4, 10, 1, 1, 160, 160), "another level");
	CHECK(!CoopExitGridsBoundTo(value, 7, 4, 10, 1, 0, 320, 160), "another width");
	CHECK(!CoopExitGridsBoundTo(value, 7, 4, 10, 1, 0, 160, 320), "another height");
	CHECK(!CoopExitGridsBoundTo(value, 0, 4, 10, 1, 0, 160, 160), "no session");
	value.unavailable = true; value.count = 0; value.entries[0] = {}; value.entries[1] = {};
	CHECK(!CoopExitGridsBoundTo(value, 7, 4, 10, 1, 0, 160, 160), "an unavailable table leaves the map file");
	ResetCoopExitGrids(value); value.sessionEpoch = 7; value.revision = 1;
	CHECK(!CoopExitGridsBoundTo(value, 7, 0, 0, 0, 0, 0, 0), "no world loaded binds to nothing");

	FillA10(value);
	CHECK(CoopExitGridAt(value, 7887) && CoopExitGridAt(value, 20000), "both exits are found");
	CHECK(!CoopExitGridAt(value, 7886) && !CoopExitGridAt(value, 7888) && !CoopExitGridAt(value, 0) &&
		!CoopExitGridAt(value, 25599) && !CoopExitGridAt(value, -1), "no other tile is an exit");
	ResetCoopExitGrids(value);
	CHECK(!CoopExitGridAt(value, 0), "an empty table has no exit");
}

void Ledger(CoopExitGridsLedger& ledger, CoopExitGrids& captured)
{
	CHECK(!ledger.beginSession(0), "a session needs an epoch");
	CHECK(ledger.beginSession(9) && ledger.value().revision == 1 && !ledger.value().loaded &&
		ValidCoopExitGrids(ledger.value()), "a session starts at revision 1 with no world");
	CHECK(!ledger.beginSession(10), "one session at a time");
	ResetCoopExitGrids(captured);
	CHECK(ledger.observe(captured) && ledger.value().revision == 1, "no world again: no new revision");
	FillA10(captured); captured.count = 1; captured.entries[1] = {};
	CHECK(ledger.observe(captured) && ledger.value().revision == 2 && ledger.value().sessionEpoch == 9 &&
		captured.revision == 2 && ledger.value().count == 1, "A10 loads: a new revision");
	FillA10(captured); captured.count = 1; captured.entries[1] = {};
	CHECK(ledger.observe(captured) && ledger.value().revision == 2, "the same table: the same revision");
	FillA10(captured);
	CHECK(ledger.observe(captured) && ledger.value().revision == 3 && ledger.value().count == 2,
		"an exit added in play: a new revision");
	FillA10(captured); captured.worldGeneration = 5;
	CHECK(ledger.observe(captured) && ledger.value().revision == 4, "the same exits in a new world: a new revision");
	FillA10(captured); captured.entries[0].grid = 30000;
	CHECK(!ledger.observe(captured) && ledger.value().revision == 4, "an invalid capture changes nothing");
	ledger.clear();
	CHECK(!ledger.value().sessionEpoch && !ledger.value().revision && ledger.beginSession(11) &&
		ledger.value().revision == 1, "a cleared ledger starts a new session");
}
}

int main()
{
	const auto value = std::make_unique<CoopExitGrids>();
	const auto decoded = std::make_unique<CoopExitGrids>();
	const auto bytes = std::make_unique<CoopExitGridsBytes>();
	const auto ledger = std::make_unique<CoopExitGridsLedger>();
	Codec(*value, *decoded, *bytes);
	Invalid(*value, *decoded, *bytes);
	Binding(*value);
	Ledger(*ledger, *value);
	std::printf("co-op exit grids: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
