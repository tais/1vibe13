#ifndef MULTIPLAYER_COOP_LAMPS_H
#define MULTIPLAYER_COOP_LAMPS_H

#include "CoopSessionProtocol.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace CoopSession
{
// The lamps that burn in the authority's loaded world: the map's own by the
// time of day, flares, break lights and flashlights. A client's clock and map
// file cannot tell it which ones do, so without this record every lit room and
// basement is as dark as the night around it. Full replacement, revisioned like
// the revealed rooms. A shape is the name of stock's light file.
inline constexpr const char* CoopLampsMessageName = "coop.lamps";
// The game's own maps have at most 211 lamps (J8_B3) in at most 7 shapes; stock
// keeps 32 shapes in memory.
inline constexpr std::size_t MaximumCoopLamps = 1024;
inline constexpr std::size_t MaximumCoopLampShapes = 32;
inline constexpr std::size_t CoopLampShapeNameSize = 32;
// The largest world the tactical snapshot accepts (columns and rows).
inline constexpr std::uint16_t MaximumCoopLampsWorldSide = 2000;
inline constexpr std::size_t CoopLampsHeaderWireSize = 40;
// Both tables are whole units, so the length alone tells a cut-off record.
inline constexpr std::size_t CoopLampsUnitWireSize = 8;
inline constexpr std::size_t MaximumCoopLampsWireSize = CoopLampsHeaderWireSize +
	MaximumCoopLampShapes * CoopLampShapeNameSize + MaximumCoopLamps * CoopLampsUnitWireSize;

struct CoopLamp
{
	std::uint16_t column = 0, row = 0;
	std::uint8_t shape = 0;
	// It lights roofs only, as stock's lights on a roof do.
	bool onRoof = false;
};
using CoopLampShapeName = std::array<char, CoopLampShapeNameSize>;

struct CoopLamps
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t revision = 0;
	// No tactical world is loaded: every field below is zero.
	bool loaded = false;
	// More lamps than the record carries: clients keep the ones they have.
	bool unavailable = false;
	std::uint64_t worldGeneration = 0;
	std::int16_t sectorX = 0, sectorY = 0;
	std::int8_t sectorZ = 0;
	// Shapes [0, shapeCount) by name and lamps [0, count) by row, column, shape
	// and roof, both strictly ascending; the rest stay empty.
	std::uint8_t shapeCount = 0;
	std::uint16_t count = 0;
	std::array<CoopLampShapeName, MaximumCoopLampShapes> shapes{};
	std::array<CoopLamp, MaximumCoopLamps> lamps{};
};
using CoopLampsBytes = std::array<std::uint8_t, MaximumCoopLampsWireSize>;

inline bool operator==(const CoopLamp& a, const CoopLamp& b) noexcept
{
	return a.column == b.column && a.row == b.row && a.shape == b.shape && a.onRoof == b.onRoof;
}

inline bool operator<(const CoopLamp& a, const CoopLamp& b) noexcept
{
	if (a.row != b.row) return a.row < b.row;
	if (a.column != b.column) return a.column < b.column;
	if (a.shape != b.shape) return a.shape < b.shape;
	return !a.onRoof && b.onRoof;
}

// A plain file name, ended and padded with zeros: nothing that could lead a
// client out of the game's own data.
inline bool ValidCoopLampShapeName(const CoopLampShapeName& name) noexcept
{
	std::size_t length = 0;
	for (; length < name.size() && name[length]; ++length)
	{
		const char at = name[length];
		if (!((at >= 'a' && at <= 'z') || (at >= 'A' && at <= 'Z') || (at >= '0' && at <= '9') ||
			at == '-' || at == '_' || (at == '.' && length))) return false;
	}
	if (!length || length == name.size()) return false;
	for (std::size_t i = length; i < name.size(); ++i)
		if (name[i]) return false;
	return true;
}

inline bool ValidCoopLamps(const CoopLamps& value) noexcept
{
	if (!value.sessionEpoch || !value.revision || value.count > value.lamps.size() ||
		value.shapeCount > value.shapes.size()) return false;
	for (std::size_t i = value.count; i < value.lamps.size(); ++i)
		if (!(value.lamps[i] == CoopLamp{})) return false;
	for (std::size_t i = value.shapeCount; i < value.shapes.size(); ++i)
		if (value.shapes[i] != CoopLampShapeName{}) return false;
	if (!value.loaded)
		return !value.unavailable && !value.worldGeneration && !value.sectorX && !value.sectorY &&
			!value.sectorZ && !value.count && !value.shapeCount;
	if (!value.worldGeneration) return false;
	if (value.unavailable) return !value.count && !value.shapeCount;
	std::uint32_t used = 0;
	for (std::size_t i = 0; i < value.count; ++i)
	{
		const CoopLamp& lamp = value.lamps[i];
		if (lamp.column >= MaximumCoopLampsWorldSide || lamp.row >= MaximumCoopLampsWorldSide ||
			lamp.shape >= value.shapeCount || (i && !(value.lamps[i - 1] < lamp))) return false;
		used |= std::uint32_t{1} << lamp.shape;
	}
	for (std::size_t i = 0; i < value.shapeCount; ++i)
		if (!ValidCoopLampShapeName(value.shapes[i]) || !(used & (std::uint32_t{1} << i)) ||
			(i && std::strcmp(value.shapes[i - 1].data(), value.shapes[i].data()) >= 0)) return false;
	return true;
}

// Everything but the epoch and the revision.
inline bool SameCoopLampsContent(const CoopLamps& a, const CoopLamps& b) noexcept
{
	return a.loaded == b.loaded && a.unavailable == b.unavailable && a.worldGeneration == b.worldGeneration &&
		a.sectorX == b.sectorX && a.sectorY == b.sectorY && a.sectorZ == b.sectorZ &&
		a.shapeCount == b.shapeCount && a.count == b.count && a.shapes == b.shapes && a.lamps == b.lamps;
}

inline bool EncodeCoopLamps(const CoopLamps& value, CoopLampsBytes& output, std::size_t& size) noexcept
{
	if (!ValidCoopLamps(value)) return false;
	output.fill(0);
	const auto put = [&](std::size_t at, std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) output[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	output[0] = 'J'; output[1] = '2'; output[2] = 'L'; output[3] = 'P';
	put(4, CurrentProtocolVersion, 2);
	output[6] = 1;
	output[7] = static_cast<std::uint8_t>((value.loaded ? 1u : 0u) | (value.unavailable ? 2u : 0u));
	put(8, value.sessionEpoch, 8); put(16, value.revision, 8); put(24, value.worldGeneration, 8);
	put(32, static_cast<std::uint16_t>(value.sectorX), 2); put(34, static_cast<std::uint16_t>(value.sectorY), 2);
	output[36] = static_cast<std::uint8_t>(value.sectorZ);
	output[37] = value.shapeCount;
	put(38, value.count, 2);
	std::size_t at = CoopLampsHeaderWireSize;
	for (std::size_t i = 0; i < value.shapeCount; ++i, at += CoopLampShapeNameSize)
		std::memcpy(output.data() + at, value.shapes[i].data(), CoopLampShapeNameSize);
	for (std::size_t i = 0; i < value.count; ++i, at += CoopLampsUnitWireSize)
	{
		put(at, value.lamps[i].column, 2); put(at + 2, value.lamps[i].row, 2);
		output[at + 4] = value.lamps[i].shape;
		output[at + 5] = value.lamps[i].onRoof ? 1 : 0;
	}
	size = at;
	return true;
}

inline bool DecodeCoopLamps(const std::uint8_t* bytes, std::size_t size, CoopLamps& output) noexcept
{
	if (!bytes || size < CoopLampsHeaderWireSize || size > MaximumCoopLampsWireSize) return false;
	if (bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'L' || bytes[3] != 'P' || bytes[6] != 1 ||
		(bytes[7] & ~3u) != 0) return false;
	const auto get = [&](std::size_t at, unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
		return number;
	};
	if (get(4, 2) != CurrentProtocolVersion) return false;
	const std::size_t shapeCount = bytes[37], count = static_cast<std::size_t>(get(38, 2));
	if (shapeCount > MaximumCoopLampShapes || count > MaximumCoopLamps ||
		size != CoopLampsHeaderWireSize + shapeCount * CoopLampShapeNameSize + count * CoopLampsUnitWireSize) return false;
	output = {};
	output.loaded = (bytes[7] & 1u) != 0;
	output.unavailable = (bytes[7] & 2u) != 0;
	output.sessionEpoch = get(8, 8); output.revision = get(16, 8); output.worldGeneration = get(24, 8);
	output.sectorX = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(32, 2)));
	output.sectorY = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(34, 2)));
	output.sectorZ = static_cast<std::int8_t>(bytes[36]);
	output.shapeCount = static_cast<std::uint8_t>(shapeCount);
	output.count = static_cast<std::uint16_t>(count);
	std::size_t at = CoopLampsHeaderWireSize;
	for (std::size_t i = 0; i < shapeCount; ++i, at += CoopLampShapeNameSize)
		std::memcpy(output.shapes[i].data(), bytes + at, CoopLampShapeNameSize);
	for (std::size_t i = 0; i < count; ++i, at += CoopLampsUnitWireSize)
	{
		if (bytes[at + 5] > 1 || bytes[at + 6] || bytes[at + 7]) return false;
		output.lamps[i] = {static_cast<std::uint16_t>(get(at, 2)), static_cast<std::uint16_t>(get(at + 2, 2)),
			bytes[at + 4], bytes[at + 5] == 1};
	}
	return ValidCoopLamps(output);
}

// The record speaks for this world. Anything else leaves the client's light.
inline bool CoopLampsBoundTo(const CoopLamps& value, std::uint64_t sessionEpoch,
	std::uint64_t worldGeneration, std::int16_t sectorX, std::int16_t sectorY, std::int8_t sectorZ) noexcept
{
	return value.loaded && !value.unavailable && sessionEpoch && value.sessionEpoch == sessionEpoch &&
		worldGeneration && value.worldGeneration == worldGeneration && value.sectorX == sectorX &&
		value.sectorY == sectorY && value.sectorZ == sectorZ;
}

// Authority-side revisioned observation, like CoopRevealedRoomsLedger.
class CoopLampsLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		value_ = {}; value_.sessionEpoch = epoch; value_.revision = 1;
		return true;
	}
	void clear() noexcept { value_ = {}; }
	const CoopLamps& value() const noexcept { return value_; }
	// Stamps the session's epoch and revision onto captured; a content change
	// raises the revision.
	bool observe(CoopLamps& captured) noexcept
	{
		if (!value_.sessionEpoch) return false;
		captured.sessionEpoch = value_.sessionEpoch; captured.revision = value_.revision;
		if (!ValidCoopLamps(captured)) return false;
		if (SameCoopLampsContent(value_, captured)) return true;
		if (captured.revision == UINT64_MAX) return false;
		++captured.revision;
		value_ = captured;
		return true;
	}
private:
	CoopLamps value_;
};
}
#endif
