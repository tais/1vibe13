#ifndef MULTIPLAYER_COOP_MINE_FLAGS_H
#define MULTIPLAYER_COOP_MINE_FLAGS_H

#include "CoopSessionProtocol.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
// The tiles where stock's blue flag stands in the authority's loaded world: the
// mines the team has found. The flag is no part of the map file, so without this
// record a client shows open ground there. A mine nobody has found is never in
// it. Full replacement, revisioned like the burning lamps.
inline constexpr const char* CoopMineFlagsMessageName = "coop.mine.flags";
inline constexpr std::size_t MaximumCoopMineFlags = 2048;
// The largest world the tactical snapshot accepts (columns and rows).
inline constexpr std::uint16_t MaximumCoopMineFlagsWorldSide = 2000;
inline constexpr std::size_t CoopMineFlagsHeaderWireSize = 40;
inline constexpr std::size_t CoopMineFlagWireSize = 4;
inline constexpr std::size_t MaximumCoopMineFlagsWireSize =
	CoopMineFlagsHeaderWireSize + MaximumCoopMineFlags * CoopMineFlagWireSize;

struct CoopMineFlag
{
	std::uint16_t column = 0, row = 0;
};

struct CoopMineFlags
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t revision = 0;
	// No tactical world is loaded: every field below is zero.
	bool loaded = false;
	// More flags than the record carries: clients keep the ones they have.
	bool unavailable = false;
	std::uint64_t worldGeneration = 0;
	std::int16_t sectorX = 0, sectorY = 0;
	std::int8_t sectorZ = 0;
	// Flags [0, count) by row and column, strictly ascending; the rest stay empty.
	std::uint16_t count = 0;
	std::array<CoopMineFlag, MaximumCoopMineFlags> flags{};
};
using CoopMineFlagsBytes = std::array<std::uint8_t, MaximumCoopMineFlagsWireSize>;

inline bool operator==(const CoopMineFlag& a, const CoopMineFlag& b) noexcept
{
	return a.column == b.column && a.row == b.row;
}

inline bool operator<(const CoopMineFlag& a, const CoopMineFlag& b) noexcept
{
	return a.row != b.row ? a.row < b.row : a.column < b.column;
}

inline bool ValidCoopMineFlags(const CoopMineFlags& value) noexcept
{
	if (!value.sessionEpoch || !value.revision || value.count > value.flags.size()) return false;
	for (std::size_t i = value.count; i < value.flags.size(); ++i)
		if (!(value.flags[i] == CoopMineFlag{})) return false;
	if (!value.loaded)
		return !value.unavailable && !value.worldGeneration && !value.sectorX && !value.sectorY &&
			!value.sectorZ && !value.count;
	if (!value.worldGeneration || (value.unavailable && value.count)) return false;
	for (std::size_t i = 0; i < value.count; ++i)
		if (value.flags[i].column >= MaximumCoopMineFlagsWorldSide || value.flags[i].row >= MaximumCoopMineFlagsWorldSide ||
			(i && !(value.flags[i - 1] < value.flags[i]))) return false;
	return true;
}

// Everything but the epoch and the revision.
inline bool SameCoopMineFlagsContent(const CoopMineFlags& a, const CoopMineFlags& b) noexcept
{
	return a.loaded == b.loaded && a.unavailable == b.unavailable && a.worldGeneration == b.worldGeneration &&
		a.sectorX == b.sectorX && a.sectorY == b.sectorY && a.sectorZ == b.sectorZ &&
		a.count == b.count && a.flags == b.flags;
}

inline bool EncodeCoopMineFlags(const CoopMineFlags& value, CoopMineFlagsBytes& output, std::size_t& size) noexcept
{
	if (!ValidCoopMineFlags(value)) return false;
	output.fill(0);
	const auto put = [&](std::size_t at, std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) output[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	output[0] = 'J'; output[1] = '2'; output[2] = 'M'; output[3] = 'F';
	put(4, CurrentProtocolVersion, 2);
	output[6] = 1;
	output[7] = static_cast<std::uint8_t>((value.loaded ? 1u : 0u) | (value.unavailable ? 2u : 0u));
	put(8, value.sessionEpoch, 8); put(16, value.revision, 8); put(24, value.worldGeneration, 8);
	put(32, static_cast<std::uint16_t>(value.sectorX), 2); put(34, static_cast<std::uint16_t>(value.sectorY), 2);
	output[36] = static_cast<std::uint8_t>(value.sectorZ);
	put(38, value.count, 2);
	std::size_t at = CoopMineFlagsHeaderWireSize;
	for (std::size_t i = 0; i < value.count; ++i, at += CoopMineFlagWireSize)
	{
		put(at, value.flags[i].column, 2);
		put(at + 2, value.flags[i].row, 2);
	}
	size = at;
	return true;
}

inline bool DecodeCoopMineFlags(const std::uint8_t* bytes, std::size_t size, CoopMineFlags& output) noexcept
{
	if (!bytes || size < CoopMineFlagsHeaderWireSize || size > MaximumCoopMineFlagsWireSize) return false;
	if (bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'M' || bytes[3] != 'F' || bytes[6] != 1 ||
		(bytes[7] & ~3u) != 0 || bytes[37] != 0) return false;
	const auto get = [&](std::size_t at, unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
		return number;
	};
	const std::size_t count = static_cast<std::size_t>(get(38, 2));
	if (get(4, 2) != CurrentProtocolVersion || count > MaximumCoopMineFlags ||
		size != CoopMineFlagsHeaderWireSize + count * CoopMineFlagWireSize) return false;
	output = {};
	output.loaded = (bytes[7] & 1u) != 0;
	output.unavailable = (bytes[7] & 2u) != 0;
	output.sessionEpoch = get(8, 8); output.revision = get(16, 8); output.worldGeneration = get(24, 8);
	output.sectorX = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(32, 2)));
	output.sectorY = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(34, 2)));
	output.sectorZ = static_cast<std::int8_t>(bytes[36]);
	output.count = static_cast<std::uint16_t>(count);
	for (std::size_t i = 0; i < count; ++i)
		output.flags[i] = {
			static_cast<std::uint16_t>(get(CoopMineFlagsHeaderWireSize + i * CoopMineFlagWireSize, 2)),
			static_cast<std::uint16_t>(get(CoopMineFlagsHeaderWireSize + i * CoopMineFlagWireSize + 2, 2))};
	return ValidCoopMineFlags(output);
}

// The record speaks for this world. Anything else leaves the client's flags.
inline bool CoopMineFlagsBoundTo(const CoopMineFlags& value, std::uint64_t sessionEpoch,
	std::uint64_t worldGeneration, std::int16_t sectorX, std::int16_t sectorY, std::int8_t sectorZ) noexcept
{
	return value.loaded && !value.unavailable && sessionEpoch && value.sessionEpoch == sessionEpoch &&
		worldGeneration && value.worldGeneration == worldGeneration && value.sectorX == sectorX &&
		value.sectorY == sectorY && value.sectorZ == sectorZ;
}

// A flag stands on this tile of a world this wide.
inline bool CoopMineFlagAt(const CoopMineFlags& value, std::int32_t grid, std::uint16_t columns) noexcept
{
	if (grid < 0 || columns == 0) return false;
	for (std::size_t i = 0; i < value.count && i < value.flags.size(); ++i)
		if (value.flags[i].column == grid % columns && value.flags[i].row == grid / columns) return true;
	return false;
}

// Authority-side revisioned observation, like CoopLampsLedger.
class CoopMineFlagsLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		value_ = {}; value_.sessionEpoch = epoch; value_.revision = 1;
		return true;
	}
	void clear() noexcept { value_ = {}; }
	const CoopMineFlags& value() const noexcept { return value_; }
	// Stamps the session's epoch and revision onto captured; a content change
	// raises the revision.
	bool observe(CoopMineFlags& captured) noexcept
	{
		if (!value_.sessionEpoch) return false;
		captured.sessionEpoch = value_.sessionEpoch; captured.revision = value_.revision;
		if (!ValidCoopMineFlags(captured)) return false;
		if (SameCoopMineFlagsContent(value_, captured)) return true;
		if (captured.revision == UINT64_MAX) return false;
		++captured.revision;
		value_ = captured;
		return true;
	}
private:
	CoopMineFlags value_;
};
}
#endif
