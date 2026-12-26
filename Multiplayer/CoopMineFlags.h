#ifndef MULTIPLAYER_COOP_MINE_FLAGS_H
#define MULTIPLAYER_COOP_MINE_FLAGS_H

#include "CoopBook.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace CoopSession
{
// Page 0 of the book's chapter MineFlags: the tiles where stock's blue flag stands in
// the authority's loaded world, the mines the team has found. The flag is no part of
// the map file, so without this page a client shows open ground there. A mine nobody
// has found is never on it. No sector loaded: no page.
inline constexpr std::size_t MaximumCoopMineFlags = 2048;
// The largest world the tactical snapshot accepts (columns and rows).
inline constexpr std::uint16_t MaximumCoopMineFlagsWorldSide = 2000;
inline constexpr std::size_t CoopMineFlagWireSize = 4;

struct CoopMineFlag
{
	std::uint16_t column = 0, row = 0;
};

struct CoopMineFlags
{
	// The client's own count of what came in; not on the page.
	std::uint64_t revision = 0;
	std::uint64_t worldGeneration = 0;
	std::int16_t sectorX = 0, sectorY = 0;
	std::int8_t sectorZ = 0;
	// Flags [0, count) by row and column, strictly ascending; the rest stay empty.
	std::uint16_t count = 0;
	std::array<CoopMineFlag, MaximumCoopMineFlags> flags{};
};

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
	if (!value.worldGeneration || value.count > value.flags.size()) return false;
	for (std::size_t i = 0; i < value.count; ++i)
		if (value.flags[i].column >= MaximumCoopMineFlagsWorldSide || value.flags[i].row >= MaximumCoopMineFlagsWorldSide ||
			(i && !(value.flags[i - 1] < value.flags[i]))) return false;
	return true;
}

inline void WriteCoopMineFlags(const CoopMineFlags& value, CoopBookWriter& page)
{
	page.u64(value.worldGeneration);
	page.i16(value.sectorX);
	page.i16(value.sectorY);
	page.i8(value.sectorZ);
	page.u16(value.count);
	for (std::size_t i = 0; i < value.count && i < value.flags.size(); ++i)
	{
		page.u16(value.flags[i].column);
		page.u16(value.flags[i].row);
	}
}

// False, and nothing in `output`, for bytes that are no such page.
inline bool ReadCoopMineFlags(const std::vector<std::uint8_t>& bytes, CoopMineFlags& output) noexcept
{
	CoopBookReader page(bytes);
	output = {};
	output.worldGeneration = page.u64();
	output.sectorX = page.i16();
	output.sectorY = page.i16();
	output.sectorZ = page.i8();
	const std::size_t count = page.count(CoopMineFlagWireSize);
	if (count <= output.flags.size())
	{
		output.count = static_cast<std::uint16_t>(count);
		for (std::size_t i = 0; i < count; ++i)
		{
			output.flags[i].column = page.u16();
			output.flags[i].row = page.u16();
		}
		if (page.done() && ValidCoopMineFlags(output)) return true;
	}
	output = {};
	return false;
}

// What the client shows of the book's page, decoded once for every page that comes in.
class CoopMineFlagsReader
{
public:
	// Null while the book has no such page.
	const CoopMineFlags* read(const CoopBookStore& book) noexcept
	{
		const CoopBookPage* const page = book.page(CoopBookChapter::MineFlags);
		if (page == nullptr) return nullptr;
		const std::uint64_t changes = book.changes(CoopBookChapter::MineFlags);
		if (flags_.revision != changes)
		{
			(void)ReadCoopMineFlags(page->bytes, flags_);
			flags_.revision = changes;
		}
		return flags_.worldGeneration != 0 ? &flags_ : nullptr;
	}

private:
	CoopMineFlags flags_;
};

// The page speaks for this world. Anything else leaves the client's flags.
inline bool CoopMineFlagsBoundTo(const CoopMineFlags& value, std::uint64_t worldGeneration,
	std::int16_t sectorX, std::int16_t sectorY, std::int8_t sectorZ) noexcept
{
	return worldGeneration && value.worldGeneration == worldGeneration && value.sectorX == sectorX &&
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
}
#endif
