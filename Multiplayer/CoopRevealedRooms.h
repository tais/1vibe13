#ifndef MULTIPLAYER_COOP_REVEALED_ROOMS_H
#define MULTIPLAYER_COOP_REVEALED_ROOMS_H

#include "CoopSessionProtocol.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
// The rooms of the authority's loaded world whose roof is gone because the
// team has looked into them (stock's gubWorldRoomHidden). A client draws its
// map file, where every room still has its roof, so without this record nobody
// in a house can be seen. Full replacement, revisioned like the exit grids.
inline constexpr const char* CoopRevealedRoomsMessageName = "coop.rooms";
// The game's own maps have at most 104 rooms (C5).
inline constexpr std::size_t MaximumCoopRevealedRooms = 1024;
inline constexpr std::size_t CoopRevealedRoomsHeaderWireSize = 40;
inline constexpr std::size_t CoopRevealedRoomsEntryWireSize = 2;
inline constexpr std::size_t MaximumCoopRevealedRoomsWireSize =
	CoopRevealedRoomsHeaderWireSize + MaximumCoopRevealedRooms * CoopRevealedRoomsEntryWireSize;

struct CoopRevealedRooms
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t revision = 0;
	// No tactical world is loaded: every field below is zero.
	bool loaded = false;
	// More seen rooms than the record carries: clients keep the roofs they have.
	bool unavailable = false;
	std::uint64_t worldGeneration = 0;
	std::int16_t sectorX = 0, sectorY = 0;
	std::int8_t sectorZ = 0;
	// Room numbers [0, count), strictly ascending; the rest stay zero.
	std::uint16_t count = 0;
	std::array<std::uint16_t, MaximumCoopRevealedRooms> rooms{};
};
using CoopRevealedRoomsBytes = std::array<std::uint8_t, MaximumCoopRevealedRoomsWireSize>;

inline bool ValidCoopRevealedRooms(const CoopRevealedRooms& value) noexcept
{
	if (!value.sessionEpoch || !value.revision || value.count > MaximumCoopRevealedRooms) return false;
	for (std::size_t i = value.count; i < value.rooms.size(); ++i)
		if (value.rooms[i]) return false;
	if (!value.loaded)
		return !value.unavailable && !value.worldGeneration && !value.sectorX && !value.sectorY &&
			!value.sectorZ && !value.count;
	if (!value.worldGeneration) return false;
	if (value.unavailable) return !value.count;
	// Room 0 is stock's "no room".
	for (std::size_t i = 0; i < value.count; ++i)
		if (!value.rooms[i] || (i && value.rooms[i] <= value.rooms[i - 1])) return false;
	return true;
}

// Everything but the epoch and the revision.
inline bool SameCoopRevealedRoomsContent(const CoopRevealedRooms& a, const CoopRevealedRooms& b) noexcept
{
	return a.loaded == b.loaded && a.unavailable == b.unavailable && a.worldGeneration == b.worldGeneration &&
		a.sectorX == b.sectorX && a.sectorY == b.sectorY && a.sectorZ == b.sectorZ && a.count == b.count &&
		a.rooms == b.rooms;
}

inline bool EncodeCoopRevealedRooms(const CoopRevealedRooms& value, CoopRevealedRoomsBytes& output,
	std::size_t& size) noexcept
{
	if (!ValidCoopRevealedRooms(value)) return false;
	output.fill(0);
	const auto put = [&](std::size_t at, std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) output[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	output[0] = 'J'; output[1] = '2'; output[2] = 'R'; output[3] = 'R';
	put(4, CurrentProtocolVersion, 2);
	output[6] = 1;
	output[7] = static_cast<std::uint8_t>((value.loaded ? 1u : 0u) | (value.unavailable ? 2u : 0u));
	put(8, value.sessionEpoch, 8); put(16, value.revision, 8); put(24, value.worldGeneration, 8);
	put(32, static_cast<std::uint16_t>(value.sectorX), 2); put(34, static_cast<std::uint16_t>(value.sectorY), 2);
	output[36] = static_cast<std::uint8_t>(value.sectorZ);
	put(38, value.count, 2);
	for (std::size_t i = 0; i < value.count; ++i)
		put(CoopRevealedRoomsHeaderWireSize + i * CoopRevealedRoomsEntryWireSize, value.rooms[i], 2);
	size = CoopRevealedRoomsHeaderWireSize + value.count * CoopRevealedRoomsEntryWireSize;
	return true;
}

inline bool DecodeCoopRevealedRooms(const std::uint8_t* bytes, std::size_t size, CoopRevealedRooms& output) noexcept
{
	if (!bytes || size < CoopRevealedRoomsHeaderWireSize || size > MaximumCoopRevealedRoomsWireSize) return false;
	if (bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'R' || bytes[3] != 'R' || bytes[6] != 1 ||
		(bytes[7] & ~3u) != 0 || bytes[37] != 0) return false;
	const auto get = [&](std::size_t at, unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
		return number;
	};
	if (get(4, 2) != CurrentProtocolVersion) return false;
	const std::size_t count = static_cast<std::size_t>(get(38, 2));
	if (count > MaximumCoopRevealedRooms ||
		size != CoopRevealedRoomsHeaderWireSize + count * CoopRevealedRoomsEntryWireSize) return false;
	output = {};
	output.loaded = (bytes[7] & 1u) != 0;
	output.unavailable = (bytes[7] & 2u) != 0;
	output.sessionEpoch = get(8, 8); output.revision = get(16, 8); output.worldGeneration = get(24, 8);
	output.sectorX = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(32, 2)));
	output.sectorY = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(34, 2)));
	output.sectorZ = static_cast<std::int8_t>(bytes[36]);
	output.count = static_cast<std::uint16_t>(count);
	for (std::size_t i = 0; i < count; ++i)
		output.rooms[i] = static_cast<std::uint16_t>(
			get(CoopRevealedRoomsHeaderWireSize + i * CoopRevealedRoomsEntryWireSize, 2));
	return ValidCoopRevealedRooms(output);
}

// The record speaks for this world. Anything else leaves the client's roofs.
inline bool CoopRevealedRoomsBoundTo(const CoopRevealedRooms& value, std::uint64_t sessionEpoch,
	std::uint64_t worldGeneration, std::int16_t sectorX, std::int16_t sectorY, std::int8_t sectorZ) noexcept
{
	return value.loaded && !value.unavailable && sessionEpoch && value.sessionEpoch == sessionEpoch &&
		worldGeneration && value.worldGeneration == worldGeneration && value.sectorX == sectorX &&
		value.sectorY == sectorY && value.sectorZ == sectorZ;
}

// Authority-side revisioned observation, like CoopExitGridsLedger.
class CoopRevealedRoomsLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		value_ = {}; value_.sessionEpoch = epoch; value_.revision = 1;
		return true;
	}
	void clear() noexcept { value_ = {}; }
	const CoopRevealedRooms& value() const noexcept { return value_; }
	// Stamps the session's epoch and revision onto captured; a content change
	// raises the revision.
	bool observe(CoopRevealedRooms& captured) noexcept
	{
		if (!value_.sessionEpoch) return false;
		captured.sessionEpoch = value_.sessionEpoch; captured.revision = value_.revision;
		if (!ValidCoopRevealedRooms(captured)) return false;
		if (SameCoopRevealedRoomsContent(value_, captured)) return true;
		if (captured.revision == UINT64_MAX) return false;
		++captured.revision;
		value_ = captured;
		return true;
	}
private:
	CoopRevealedRooms value_;
};
}
#endif
