#include "CoopRevealedRooms.h"
#include <cstdio>
#include <memory>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

static_assert(MaximumCoopRevealedRoomsWireSize == 2088, "40-byte header and 1024 rooms of 2 bytes");

CoopRevealedRooms A9()
{
	CoopRevealedRooms value;
	value.sessionEpoch = 7; value.revision = 3; value.loaded = true; value.worldGeneration = 4;
	value.sectorX = 9; value.sectorY = 1; value.sectorZ = 0;
	value.count = 3;
	value.rooms[0] = 2; value.rooms[1] = 17; value.rooms[2] = 0x1234;
	return value;
}

void Codec(CoopRevealedRooms& decoded, CoopRevealedRoomsBytes& bytes)
{
	std::size_t size = 0;
	CoopRevealedRooms value = A9();
	CHECK(EncodeCoopRevealedRooms(value, bytes, size) && size == 46, "a loaded record is 40 + 2 bytes per room");
	CHECK(bytes[0] == 'J' && bytes[1] == '2' && bytes[2] == 'R' && bytes[3] == 'R' &&
		bytes[4] + bytes[5] * 256 == CurrentProtocolVersion && bytes[6] == 1 && bytes[7] == 1 && bytes[8] == 7 &&
		bytes[16] == 3 && bytes[24] == 4 && bytes[32] == 9 && bytes[34] == 1 && bytes[36] == 0 && bytes[37] == 0 &&
		bytes[38] == 3 && bytes[39] == 0 && bytes[40] == 2 && bytes[42] == 17 && bytes[44] == 0x34 && bytes[45] == 0x12,
		"fixed little-endian layout");
	CHECK(DecodeCoopRevealedRooms(bytes.data(), size, decoded) && SameCoopRevealedRoomsContent(value, decoded) &&
		decoded.sessionEpoch == 7 && decoded.revision == 3, "a loaded record round-trips");

	value = {}; value.sessionEpoch = 7; value.revision = 1;
	CHECK(EncodeCoopRevealedRooms(value, bytes, size) && size == 40 &&
		DecodeCoopRevealedRooms(bytes.data(), size, decoded) && !decoded.loaded, "no world loaded: the header alone");
	value = A9(); value.unavailable = true; value.count = 0; value.rooms.fill(0);
	CHECK(EncodeCoopRevealedRooms(value, bytes, size) && size == 40 &&
		DecodeCoopRevealedRooms(bytes.data(), size, decoded) && decoded.loaded && decoded.unavailable,
		"an unavailable record names its world and carries no rooms");
	value = A9(); value.count = static_cast<std::uint16_t>(MaximumCoopRevealedRooms);
	for (std::size_t i = 0; i < MaximumCoopRevealedRooms; ++i) value.rooms[i] = static_cast<std::uint16_t>(1 + i * 60);
	CHECK(EncodeCoopRevealedRooms(value, bytes, size) && size == MaximumCoopRevealedRoomsWireSize &&
		DecodeCoopRevealedRooms(bytes.data(), size, decoded) && SameCoopRevealedRoomsContent(value, decoded),
		"the longest list round-trips");
}

void Invalid(CoopRevealedRooms& decoded, CoopRevealedRoomsBytes& bytes)
{
	std::size_t size = 0;
	const auto refused = [&](const CoopRevealedRooms& value, const char* message) {
		CHECK(!EncodeCoopRevealedRooms(value, bytes, size), message); };
	auto value = A9(); value.sessionEpoch = 0; refused(value, "no session epoch");
	value = A9(); value.revision = 0; refused(value, "no revision");
	value = A9(); value.rooms[0] = 0; refused(value, "room 0 is no room");
	value = A9(); value.rooms[1] = 2; refused(value, "a room listed twice");
	value = A9(); value.rooms[0] = 18; refused(value, "rooms out of order");
	value = A9(); value.rooms[3] = 9; refused(value, "a stray room past the count");
	value = A9(); value.worldGeneration = 0; refused(value, "a loaded world without a generation");
	value = A9(); value.unavailable = true; refused(value, "an unavailable record with rooms");
	value = {}; value.sessionEpoch = 7; value.revision = 1; value.sectorX = 9;
	refused(value, "no world loaded but a sector named");

	CHECK(EncodeCoopRevealedRooms(A9(), bytes, size), "the A9 record encodes");
	const auto rejected = [&](std::size_t at, std::uint8_t byte, const char* message) {
		CoopRevealedRoomsBytes copy = bytes;
		copy[at] = byte;
		CHECK(!DecodeCoopRevealedRooms(copy.data(), size, decoded), message);
	};
	rejected(2, 'X', "another record's magic");
	rejected(4, static_cast<std::uint8_t>(CurrentProtocolVersion + 1), "another protocol version");
	rejected(6, 2, "an unknown kind");
	rejected(7, 5, "an unknown flag");
	rejected(37, 1, "the reserved byte");
	rejected(38, 4, "a count the size does not carry");
	rejected(40, 17, "a repeated room on the wire");
	CHECK(!DecodeCoopRevealedRooms(bytes.data(), size - 1, decoded) &&
		!DecodeCoopRevealedRooms(bytes.data(), size + 2, decoded) &&
		!DecodeCoopRevealedRooms(bytes.data(), 39, decoded) && !DecodeCoopRevealedRooms(nullptr, size, decoded) &&
		!DecodeCoopRevealedRooms(bytes.data(), MaximumCoopRevealedRoomsWireSize + 2, decoded), "a wrong length");
}

void Binding()
{
	auto value = A9();
	CHECK(CoopRevealedRoomsBoundTo(value, 7, 4, 9, 1, 0), "the record binds to its own world");
	CHECK(!CoopRevealedRoomsBoundTo(value, 8, 4, 9, 1, 0) && !CoopRevealedRoomsBoundTo(value, 7, 5, 9, 1, 0) &&
		!CoopRevealedRoomsBoundTo(value, 7, 4, 10, 1, 0) && !CoopRevealedRoomsBoundTo(value, 7, 4, 9, 2, 0) &&
		!CoopRevealedRoomsBoundTo(value, 7, 4, 9, 1, 1), "another session, world, sector or level");
	value.unavailable = true;
	CHECK(!CoopRevealedRoomsBoundTo(value, 7, 4, 9, 1, 0), "an unavailable record takes no roof off");
	value = {}; value.sessionEpoch = 7; value.revision = 1;
	CHECK(!CoopRevealedRoomsBoundTo(value, 7, 0, 0, 0, 0), "no world loaded binds to nothing");
}

void Ledger(CoopRevealedRoomsLedger& ledger)
{
	CHECK(!ledger.beginSession(0) && ledger.beginSession(9) && !ledger.beginSession(10) &&
		ledger.value().revision == 1 && !ledger.value().loaded, "one session, from revision 1, with no world");
	CoopRevealedRooms captured;
	CHECK(ledger.observe(captured) && ledger.value().revision == 1, "no world again: no new revision");
	captured = A9();
	CHECK(ledger.observe(captured) && ledger.value().revision == 2 && ledger.value().sessionEpoch == 9 &&
		ledger.value().count == 3, "A9 loads: a new revision");
	captured = A9();
	CHECK(ledger.observe(captured) && ledger.value().revision == 2, "the same rooms: the same revision");
	captured = A9(); captured.count = 4; captured.rooms[3] = 0x2000;
	CHECK(ledger.observe(captured) && ledger.value().revision == 3, "one more room seen: a new revision");
	captured = A9(); captured.rooms[1] = 1;
	CHECK(!ledger.observe(captured) && ledger.value().revision == 3, "an invalid capture changes nothing");
	ledger.clear();
	CHECK(!ledger.value().sessionEpoch && ledger.beginSession(11), "a cleared ledger starts a new session");
}
}

int main()
{
	const auto decoded = std::make_unique<CoopRevealedRooms>();
	const auto bytes = std::make_unique<CoopRevealedRoomsBytes>();
	const auto ledger = std::make_unique<CoopRevealedRoomsLedger>();
	Codec(*decoded, *bytes);
	Invalid(*decoded, *bytes);
	Binding();
	Ledger(*ledger);
	std::printf("co-op revealed rooms: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
