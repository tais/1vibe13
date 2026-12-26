#include "CoopLamps.h"
#include "CoopMineFlags.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

static_assert(MaximumCoopLampsWireSize == 9256, "40-byte header, 32 names of 32 bytes and 1024 lamps of 8 bytes");

void Name(CoopLamps& value, std::size_t shape, const char* name)
{
	value.shapes[shape] = {};
	std::strncpy(value.shapes[shape].data(), name, value.shapes[shape].size());
}

void SanMona(CoopLamps& value)
{
	value = {};
	value.sessionEpoch = 7; value.revision = 3; value.loaded = true; value.worldGeneration = 4;
	value.sectorX = 5; value.sectorY = 4; value.sectorZ = 1;
	value.shapeCount = 2; value.count = 3;
	Name(value, 0, "L-R05.LHT"); Name(value, 1, "Light4");
	value.lamps[0] = {0x0123, 80, 0, false}; value.lamps[1] = {12, 81, 0, true}; value.lamps[2] = {12, 81, 1, false};
}

void Codec(CoopLamps& value, CoopLamps& decoded, CoopLampsBytes& bytes)
{
	std::size_t size = 0;
	SanMona(value);
	CHECK(EncodeCoopLamps(value, bytes, size) && size == 40 + 2 * 32 + 3 * 8, "names and lamps follow the header");
	CHECK(bytes[0] == 'J' && bytes[1] == '2' && bytes[2] == 'L' && bytes[3] == 'P' &&
		bytes[4] + bytes[5] * 256 == CurrentProtocolVersion && bytes[6] == 1 && bytes[7] == 1 && bytes[8] == 7 &&
		bytes[16] == 3 && bytes[24] == 4 && bytes[32] == 5 && bytes[34] == 4 && bytes[36] == 1 && bytes[37] == 2 &&
		bytes[38] == 3 && bytes[39] == 0, "the header's bytes");
	CHECK(std::memcmp(bytes.data() + 40, "L-R05.LHT\0", 10) == 0 && std::memcmp(bytes.data() + 72, "Light4\0", 7) == 0 &&
		bytes[104] == 0x23 && bytes[105] == 0x01 && bytes[106] == 80 && bytes[108] == 0 && bytes[109] == 0 &&
		bytes[112] == 12 && bytes[114] == 81 && bytes[117] == 1 && bytes[124] == 1 && bytes[125] == 0,
		"names and lamps, low byte first");
	CHECK(DecodeCoopLamps(bytes.data(), size, decoded) && SameCoopLampsContent(value, decoded) &&
		decoded.sessionEpoch == 7 && decoded.revision == 3, "a record comes back as it was");
	value = {}; value.sessionEpoch = 7; value.revision = 1;
	CHECK(EncodeCoopLamps(value, bytes, size) && size == 40 && DecodeCoopLamps(bytes.data(), size, decoded) &&
		!decoded.loaded, "no world loaded: the header alone");
	SanMona(value); value.count = 0; value.shapeCount = 0; value.lamps.fill({}); value.shapes.fill({});
	CHECK(EncodeCoopLamps(value, bytes, size) && size == 40 && DecodeCoopLamps(bytes.data(), size, decoded) &&
		decoded.loaded && !decoded.count, "a world where no lamp burns");
	value.unavailable = true;
	CHECK(EncodeCoopLamps(value, bytes, size) && size == 40 && DecodeCoopLamps(bytes.data(), size, decoded) &&
		decoded.unavailable, "more lamps than fit: only the word that it is so");
	SanMona(value);
	value.count = static_cast<std::uint16_t>(MaximumCoopLamps); value.shapeCount = MaximumCoopLampShapes;
	for (std::size_t i = 0; i < MaximumCoopLampShapes; ++i)
		Name(value, i, std::string("shape").append(1, static_cast<char>('A' + i / 26)).append(1, static_cast<char>('a' + i % 26)).c_str());
	for (std::size_t i = 0; i < MaximumCoopLamps; ++i)
		value.lamps[i] = {1999, static_cast<std::uint16_t>(i), static_cast<std::uint8_t>(i % MaximumCoopLampShapes), i % 2 != 0};
	CHECK(EncodeCoopLamps(value, bytes, size) && size == MaximumCoopLampsWireSize &&
		DecodeCoopLamps(bytes.data(), size, decoded) && SameCoopLampsContent(value, decoded), "the longest record");
}

void Invalid(CoopLamps& value, CoopLamps& decoded, CoopLampsBytes& bytes, CoopLampsBytes& copy)
{
	std::size_t size = 0;
	const auto refused = [&](const char* message, auto change) {
		SanMona(value); change(value); CHECK(!EncodeCoopLamps(value, bytes, size), message); };
	refused("no session", [](CoopLamps& v) { v.sessionEpoch = 0; });
	refused("no revision", [](CoopLamps& v) { v.revision = 0; });
	refused("no world", [](CoopLamps& v) { v.worldGeneration = 0; });
	refused("lamps without a loaded world", [](CoopLamps& v) { v.loaded = false; });
	refused("lamps in a record that says it has none", [](CoopLamps& v) { v.unavailable = true; });
	refused("the same lamp twice", [](CoopLamps& v) { v.lamps[2] = v.lamps[1]; });
	refused("lamps out of order", [](CoopLamps& v) { v.lamps[0].row = 90; });
	refused("a lamp of a shape that is not there", [](CoopLamps& v) { v.lamps[2].shape = 2; });
	refused("a shape no lamp has", [](CoopLamps& v) { v.lamps[2] = {}; v.count = 2; });
	refused("a lamp outside every world", [](CoopLamps& v) { v.lamps[2].column = 2000; });
	refused("a lamp after the last one", [](CoopLamps& v) { v.lamps[3].row = 1; });
	refused("a name after the last one", [](CoopLamps& v) { v.shapes[2][0] = 'x'; });
	refused("names out of order", [](CoopLamps& v) { v.shapes[0].swap(v.shapes[1]); });
	refused("too many lamps", [](CoopLamps& v) { v.count = static_cast<std::uint16_t>(MaximumCoopLamps + 1); });
	refused("too many names", [](CoopLamps& v) { v.shapeCount = MaximumCoopLampShapes + 1; });
	for (const char* name : {"", "../L-R05.LHT", "Lights/L-R05.LHT", "Lights\\L-R05.LHT", ".LHT", "C:x", "a b",
			"a-name-of-thirty-two-characters.", "L-R\xe9.LHT"})
		refused("a name that is no plain file name", [name](CoopLamps& v) { Name(v, 0, name); });
	refused("something behind the name's end", [](CoopLamps& v) { v.shapes[0][20] = 'x'; });

	SanMona(value);
	CHECK(EncodeCoopLamps(value, bytes, size), "the record encodes");
	const auto broken = [&](std::size_t at, std::uint8_t to, const char* message) {
		copy = bytes; copy[at] = to; CHECK(!DecodeCoopLamps(copy.data(), size, decoded), message); };
	broken(0, 'X', "another record"); broken(4, 99, "another protocol"); broken(6, 2, "another format");
	broken(7, 5, "an unknown flag"); broken(8, 0, "no session"); broken(37, 1, "fewer names than sent");
	broken(37, 33, "too many names"); broken(38, 2, "fewer lamps than sent"); broken(40, '/', "a path for a name");
	broken(71, 'x', "a name without an end"); broken(108, 9, "an unknown shape"); broken(109, 2, "neither roof nor ground");
	broken(110, 1, "a filled gap"); broken(111, 1, "a filled gap");
	CHECK(!DecodeCoopLamps(bytes.data(), size - 8, decoded) && !DecodeCoopLamps(bytes.data(), size + 8, decoded) &&
		!DecodeCoopLamps(bytes.data(), 39, decoded) && !DecodeCoopLamps(nullptr, size, decoded) &&
		!DecodeCoopLamps(bytes.data(), MaximumCoopLampsWireSize + 8, decoded), "a wrong length");
}

void Binding(CoopLamps& value)
{
	SanMona(value);
	CHECK(CoopLampsBoundTo(value, 7, 4, 5, 4, 1), "the record binds to its own world");
	CHECK(!CoopLampsBoundTo(value, 8, 4, 5, 4, 1) && !CoopLampsBoundTo(value, 7, 5, 5, 4, 1) &&
		!CoopLampsBoundTo(value, 7, 4, 6, 4, 1) && !CoopLampsBoundTo(value, 7, 4, 5, 5, 1) &&
		!CoopLampsBoundTo(value, 7, 4, 5, 4, 0), "another session, world, sector or level");
	value.unavailable = true;
	CHECK(!CoopLampsBoundTo(value, 7, 4, 5, 4, 1), "an unavailable record leaves the light alone");
	value = {}; value.sessionEpoch = 7; value.revision = 1;
	CHECK(!CoopLampsBoundTo(value, 7, 0, 0, 0, 0), "no world loaded binds to nothing");
}

void Ledger(CoopLampsLedger& ledger, CoopLamps& captured)
{
	SanMona(captured);
	CHECK(!ledger.observe(captured) && !ledger.beginSession(0) && ledger.beginSession(9) && !ledger.beginSession(10) &&
		ledger.value().revision == 1 && !ledger.value().loaded, "one session, starting without a world");
	CHECK(ledger.observe(captured) && captured.sessionEpoch == 9 && ledger.value().revision == 2 &&
		SameCoopLampsContent(ledger.value(), captured), "the first world's lamps are news");
	CHECK(ledger.observe(captured) && ledger.value().revision == 2, "the same lamps are not");
	captured.lamps[2] = {}; captured.count = 2; captured.shapes[1] = {}; captured.shapeCount = 1;
	CHECK(ledger.observe(captured) && ledger.value().revision == 3 && ledger.value().count == 2, "a lamp that went out is");
	captured.count = 1;
	CHECK(!ledger.observe(captured) && ledger.value().revision == 3 && ledger.value().count == 2, "a broken capture changes nothing");
	ledger.clear();
	CHECK(!ledger.value().sessionEpoch && ledger.beginSession(11), "and a new session may begin");
}

// The flags beside the mines the team found: a page of the shared book.
void MineFlags(CoopMineFlags& value, CoopMineFlags& decoded)
{
	const auto field = [&] {
		value = {};
		value.worldGeneration = 4; value.sectorX = 13; value.sectorY = 7; value.count = 2;
		value.flags[0] = {0x0123, 80}; value.flags[1] = {12, 81};
	};
	const auto page = [&] { CoopBookWriter writer; WriteCoopMineFlags(value, writer); return writer.bytes(); };
	const auto same = [&] {
		return decoded.worldGeneration == value.worldGeneration && decoded.sectorX == value.sectorX &&
			decoded.sectorY == value.sectorY && decoded.sectorZ == value.sectorZ && decoded.count == value.count &&
			decoded.flags == value.flags;
	};
	field();
	value.sectorZ = -1;
	const auto bytes = page();
	CHECK(bytes.size() == 23 && ReadCoopMineFlags(bytes, decoded) && same(), "a page comes back as it was");
	CHECK(CoopMineFlagAt(value, 80 * 360 + 0x0123, 360) && CoopMineFlagAt(value, 81 * 360 + 12, 360) &&
		!CoopMineFlagAt(value, 81 * 360 + 13, 360) && !CoopMineFlagAt(value, -1, 360) && !CoopMineFlagAt(value, 12, 0),
		"a tile has a flag or not");
	const auto rejects = [&](const std::vector<std::uint8_t>& from) {
		return !ReadCoopMineFlags(from, decoded) && !decoded.worldGeneration && !decoded.count && decoded.flags[0] == CoopMineFlag{};
	};
	for (std::size_t size = 0; size < bytes.size(); ++size)
		CHECK(rejects({bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)}), "a page cut short");
	auto longer = bytes;
	longer.push_back(0);
	CHECK(rejects(longer), "a page with something behind it");
	const auto broken = [&](std::size_t at, std::uint8_t to, const char* message) {
		auto copy = bytes; copy[at] = to; CHECK(rejects(copy), message); };
	broken(0, 0, "no world"); broken(13, 1, "fewer tiles than sent"); broken(14, 255, "far more tiles than sent");
	broken(17, 82, "tiles out of order"); broken(22, 255, "a tile outside every world");
	const auto refused = [&](const char* message, auto change) {
		field(); change(value); CHECK(rejects(page()), message); };
	refused("the same tile twice", [](CoopMineFlags& v) { v.flags[1] = v.flags[0]; });
	refused("a column outside every world", [](CoopMineFlags& v) { v.flags[1].column = 2000; });
	field();
	value.count = static_cast<std::uint16_t>(MaximumCoopMineFlags);
	for (std::size_t i = 0; i < MaximumCoopMineFlags; ++i)
		value.flags[i] = {static_cast<std::uint16_t>(i % 100), static_cast<std::uint16_t>(i / 100)};
	auto longest = page();
	CHECK(longest.size() < MaximumCoopBookPageBytes && ReadCoopMineFlags(longest, decoded) && same(), "the longest page");
	longest[13] = 1; longest[14] = 8;
	longest.insert(longest.end(), {0xFF, 0, 0xFF, 0});
	CHECK(rejects(longest), "one tile too many");
	field();
	CHECK(CoopMineFlagsBoundTo(value, 4, 13, 7, 0) && !CoopMineFlagsBoundTo(value, 5, 13, 7, 0) &&
		!CoopMineFlagsBoundTo(value, 4, 12, 7, 0) && !CoopMineFlagsBoundTo(value, 4, 13, 8, 0) &&
		!CoopMineFlagsBoundTo(value, 4, 13, 7, 1) && !CoopMineFlagsBoundTo(CoopMineFlags{}, 0, 0, 0, 0),
		"the page speaks for its own world alone");
}

// What the client reads from the book: every page that comes in, and nothing from a
// session before.
void MineFlagsOfTheBook(CoopMineFlags& value)
{
	struct Session { CoopBookStore book; CoopMineFlagsReader reader; std::uint64_t pages = 0; };
	const auto arrives = [&](Session& session, bool sector, std::uint16_t column) {
		value = {};
		value.worldGeneration = 4; value.sectorX = 13; value.sectorY = 7; value.count = 1; value.flags[0] = {column, 80};
		CoopBookWriter writer;
		if (sector) WriteCoopMineFlags(value, writer);
		CoopBookPage page;
		page.sessionEpoch = 9; page.revision = ++session.pages; page.chapter = CoopBookChapter::MineFlags;
		page.bytes = writer.bytes();
		std::vector<std::uint8_t> wire;
		return EncodeCoopBookPage(page, wire) && session.book.receive(wire.data(), wire.size(), 9);
	};
	const auto shows = [](Session& session, std::uint16_t column) {
		const CoopMineFlags* const flags = session.reader.read(session.book);
		return flags != nullptr && flags->count == 1 && flags->flags[0].column == column;
	};
	const auto first = std::make_unique<Session>(), second = std::make_unique<Session>();
	CHECK(first->reader.read(first->book) == nullptr, "no page, no flags");
	CHECK(arrives(*first, true, 5) && shows(*first, 5) && shows(*first, 5), "the first page");
	const std::uint64_t seen = first->reader.read(first->book)->revision;
	CHECK(arrives(*first, true, 6) && shows(*first, 6) && first->reader.read(first->book)->revision != seen, "a newer one");
	CHECK(arrives(*first, false, 0) && first->reader.read(first->book) == nullptr, "no sector is loaded");
	CHECK(arrives(*first, true, 7) && shows(*first, 7), "and the next one is");
	first->book.disconnected();
	CHECK(first->reader.read(first->book) == nullptr, "without a connection there is no page");
	first->pages = 0;
	CHECK(arrives(*first, true, 8) && shows(*first, 8), "the server's first page after it is read");
	CHECK(arrives(*second, true, 9) && shows(*second, 9), "a new session starts with its own first page");
}
}

int main()
{
	const auto value = std::make_unique<CoopLamps>(), decoded = std::make_unique<CoopLamps>();
	const auto bytes = std::make_unique<CoopLampsBytes>(), copy = std::make_unique<CoopLampsBytes>();
	const auto ledger = std::make_unique<CoopLampsLedger>();
	Codec(*value, *decoded, *bytes);
	Invalid(*value, *decoded, *bytes, *copy);
	Binding(*value);
	Ledger(*ledger, *value);
	const auto flags = std::make_unique<CoopMineFlags>(), decodedFlags = std::make_unique<CoopMineFlags>();
	MineFlags(*flags, *decodedFlags);
	MineFlagsOfTheBook(*flags);
	std::printf("coop lamps: %d failures\n", failures);
	return failures ? 1 : 0;
}
