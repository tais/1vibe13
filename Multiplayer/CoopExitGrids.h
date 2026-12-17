#ifndef MULTIPLAYER_COOP_EXIT_GRIDS_H
#define MULTIPLAYER_COOP_EXIT_GRIDS_H

#include "CoopSessionProtocol.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
// The loaded world's live exit-grid table on the authority, replicated to every
// campaign-ready peer. A client reads exits only from its untouched map file,
// so it never sees the ones added or removed in play (the Omerta hideout
// trapdoor GOTO_HIDEOUT adds, the O3 statue route, UB's removals). Full
// replacement, revisioned like the conversation record; the server still
// checks every exit it plans or routes to.
inline constexpr const char* CoopExitGridsMessageName = "coop.exitgrids";
inline constexpr std::size_t MaximumCoopExitGrids = 4096;
inline constexpr std::size_t CoopExitGridsHeaderWireSize = 48;
inline constexpr std::size_t CoopExitGridsEntryWireSize = 12;
inline constexpr std::size_t MaximumCoopExitGridsWireSize =
	CoopExitGridsHeaderWireSize + MaximumCoopExitGrids * CoopExitGridsEntryWireSize;
// The largest world the tactical snapshot accepts (columns and rows).
inline constexpr std::uint16_t MaximumCoopExitGridsWorldSide = 2000;

struct CoopExitGrid
{
	std::int32_t grid = 0;
	// Where the exit leads: the sweet spot and the sector, as EXITGRID holds
	// them. Not judged here; the server checks them when it plans.
	std::int32_t destinationGrid = 0;
	std::uint8_t sectorX = 0, sectorY = 0, sectorZ = 0;
};

// About 48 KB: keep instances in heap-owned members, never on the stack.
struct CoopExitGrids
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t revision = 0;
	// No tactical world is loaded: every field below is zero.
	bool loaded = false;
	// A world is loaded but its table could not be captured (too many exits, an
	// exit outside the world): clients fall back to their map file.
	bool unavailable = false;
	std::uint64_t worldGeneration = 0;
	std::int16_t sectorX = 0, sectorY = 0;
	std::int8_t sectorZ = 0;
	std::uint16_t columns = 0, rows = 0;
	// Entries [0, count) by strictly ascending grid; the rest stay zero.
	std::uint16_t count = 0;
	std::array<CoopExitGrid, MaximumCoopExitGrids> entries{};
};
using CoopExitGridsBytes = std::array<std::uint8_t, MaximumCoopExitGridsWireSize>;

inline bool SameCoopExitGrid(const CoopExitGrid& a, const CoopExitGrid& b) noexcept
{
	return a.grid == b.grid && a.destinationGrid == b.destinationGrid && a.sectorX == b.sectorX &&
		a.sectorY == b.sectorY && a.sectorZ == b.sectorZ;
}

// In place: a 48 KB temporary would land on the stack.
inline void ResetCoopExitGrids(CoopExitGrids& value) noexcept
{
	value.sessionEpoch = 0; value.revision = 0; value.loaded = false; value.unavailable = false;
	value.worldGeneration = 0; value.sectorX = 0; value.sectorY = 0; value.sectorZ = 0;
	value.columns = 0; value.rows = 0; value.count = 0;
	value.entries.fill(CoopExitGrid{});
}

inline bool ValidCoopExitGrids(const CoopExitGrids& value) noexcept
{
	if (!value.sessionEpoch || !value.revision || value.count > MaximumCoopExitGrids) return false;
	const CoopExitGrid empty{};
	for (std::size_t i = value.count; i < value.entries.size(); ++i)
		if (!SameCoopExitGrid(value.entries[i], empty)) return false;
	if (!value.loaded)
		return !value.unavailable && !value.worldGeneration && !value.sectorX && !value.sectorY &&
			!value.sectorZ && !value.columns && !value.rows && !value.count;
	if (!value.worldGeneration || !value.columns || !value.rows ||
		value.columns > MaximumCoopExitGridsWorldSide || value.rows > MaximumCoopExitGridsWorldSide) return false;
	if (value.unavailable) return !value.count;
	const std::int64_t tiles = static_cast<std::int64_t>(value.columns) * value.rows;
	for (std::size_t i = 0; i < value.count; ++i)
	{
		const std::int32_t grid = value.entries[i].grid;
		if (grid < 0 || grid >= tiles) return false;
		if (i && grid <= value.entries[i - 1].grid) return false;
	}
	return true;
}

// Everything but the epoch and the revision.
inline bool SameCoopExitGridsContent(const CoopExitGrids& a, const CoopExitGrids& b) noexcept
{
	if (a.loaded != b.loaded || a.unavailable != b.unavailable || a.worldGeneration != b.worldGeneration ||
		a.sectorX != b.sectorX || a.sectorY != b.sectorY || a.sectorZ != b.sectorZ ||
		a.columns != b.columns || a.rows != b.rows || a.count != b.count) return false;
	for (std::size_t i = 0; i < a.count && i < a.entries.size(); ++i)
		if (!SameCoopExitGrid(a.entries[i], b.entries[i])) return false;
	return true;
}

inline bool EncodeCoopExitGrids(const CoopExitGrids& value, CoopExitGridsBytes& output, std::size_t& size) noexcept
{
	if (!ValidCoopExitGrids(value)) return false;
	output.fill(0);
	const auto put = [&](std::size_t at, std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) output[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	output[0] = 'J'; output[1] = '2'; output[2] = 'X'; output[3] = 'G';
	put(4, CurrentProtocolVersion, 2);
	output[6] = 1;
	output[7] = static_cast<std::uint8_t>((value.loaded ? 1u : 0u) | (value.unavailable ? 2u : 0u));
	put(8, value.sessionEpoch, 8); put(16, value.revision, 8); put(24, value.worldGeneration, 8);
	put(32, static_cast<std::uint16_t>(value.sectorX), 2); put(34, static_cast<std::uint16_t>(value.sectorY), 2);
	output[36] = static_cast<std::uint8_t>(value.sectorZ);
	put(38, value.columns, 2); put(40, value.rows, 2); put(42, value.count, 2);
	std::size_t at = CoopExitGridsHeaderWireSize;
	for (std::size_t i = 0; i < value.count; ++i, at += CoopExitGridsEntryWireSize)
	{
		const CoopExitGrid& exit = value.entries[i];
		put(at, static_cast<std::uint32_t>(exit.grid), 4);
		put(at + 4, static_cast<std::uint32_t>(exit.destinationGrid), 4);
		output[at + 8] = exit.sectorX; output[at + 9] = exit.sectorY; output[at + 10] = exit.sectorZ;
	}
	size = at;
	return true;
}

// Decodes into output in place (pass a heap-owned scratch; it is left
// unspecified on failure).
inline bool DecodeCoopExitGrids(const std::uint8_t* bytes, std::size_t size, CoopExitGrids& output) noexcept
{
	if (!bytes || size < CoopExitGridsHeaderWireSize || size > MaximumCoopExitGridsWireSize ||
		(size - CoopExitGridsHeaderWireSize) % CoopExitGridsEntryWireSize != 0) return false;
	if (bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'X' || bytes[3] != 'G' || bytes[6] != 1 ||
		(bytes[7] & ~3u) != 0 || bytes[37] != 0) return false;
	for (std::size_t i = 44; i < 48; ++i) if (bytes[i]) return false;
	const auto get = [&](std::size_t at, unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
		return number;
	};
	if (get(4, 2) != CurrentProtocolVersion) return false;
	const std::size_t count = static_cast<std::size_t>(get(42, 2));
	if (count > MaximumCoopExitGrids ||
		size != CoopExitGridsHeaderWireSize + count * CoopExitGridsEntryWireSize) return false;
	ResetCoopExitGrids(output);
	output.loaded = (bytes[7] & 1u) != 0;
	output.unavailable = (bytes[7] & 2u) != 0;
	output.sessionEpoch = get(8, 8); output.revision = get(16, 8); output.worldGeneration = get(24, 8);
	output.sectorX = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(32, 2)));
	output.sectorY = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(34, 2)));
	output.sectorZ = static_cast<std::int8_t>(bytes[36]);
	output.columns = static_cast<std::uint16_t>(get(38, 2));
	output.rows = static_cast<std::uint16_t>(get(40, 2));
	output.count = static_cast<std::uint16_t>(count);
	std::size_t at = CoopExitGridsHeaderWireSize;
	for (std::size_t i = 0; i < count; ++i, at += CoopExitGridsEntryWireSize)
	{
		if (bytes[at + 11]) return false;
		CoopExitGrid& exit = output.entries[i];
		exit.grid = static_cast<std::int32_t>(static_cast<std::uint32_t>(get(at, 4)));
		exit.destinationGrid = static_cast<std::int32_t>(static_cast<std::uint32_t>(get(at + 4, 4)));
		exit.sectorX = bytes[at + 8]; exit.sectorY = bytes[at + 9]; exit.sectorZ = bytes[at + 10];
	}
	return ValidCoopExitGrids(output);
}

// The record speaks for this world: the loaded table of this session, world
// generation, sector and size. Anything else leaves the client on its map file.
inline bool CoopExitGridsBoundTo(const CoopExitGrids& value, std::uint64_t sessionEpoch,
	std::uint64_t worldGeneration, std::int16_t sectorX, std::int16_t sectorY, std::int8_t sectorZ,
	std::uint16_t columns, std::uint16_t rows) noexcept
{
	return value.loaded && !value.unavailable && sessionEpoch && value.sessionEpoch == sessionEpoch &&
		worldGeneration && value.worldGeneration == worldGeneration && value.sectorX == sectorX &&
		value.sectorY == sectorY && value.sectorZ == sectorZ && value.columns == columns && value.rows == rows;
}

// GetExitGrid's question on the replicated table (binary search).
inline bool CoopExitGridAt(const CoopExitGrids& value, std::int32_t grid) noexcept
{
	std::size_t low = 0, high = value.count < value.entries.size() ? value.count : value.entries.size();
	while (low < high)
	{
		const std::size_t middle = low + (high - low) / 2;
		const std::int32_t at = value.entries[middle].grid;
		if (at == grid) return true;
		if (at < grid) low = middle + 1;
		else high = middle;
	}
	return false;
}

// Authority-side revisioned observation, like CoopConversationLedger, but in
// place: the capture is about 48 KB.
class CoopExitGridsLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		ResetCoopExitGrids(value_); value_.sessionEpoch = epoch; value_.revision = 1;
		return true;
	}
	void clear() noexcept { ResetCoopExitGrids(value_); }
	const CoopExitGrids& value() const noexcept { return value_; }
	// Stamps the session's epoch and revision onto captured; a content change
	// raises the revision.
	bool observe(CoopExitGrids& captured) noexcept
	{
		if (!value_.sessionEpoch) return false;
		captured.sessionEpoch = value_.sessionEpoch; captured.revision = value_.revision;
		if (!ValidCoopExitGrids(captured)) return false;
		if (SameCoopExitGridsContent(value_, captured)) return true;
		if (captured.revision == UINT64_MAX) return false;
		++captured.revision;
		value_ = captured;
		return true;
	}
private:
	CoopExitGrids value_;
};
}
#endif
