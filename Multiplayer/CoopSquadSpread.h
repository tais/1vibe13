#ifndef MULTIPLAYER_COOP_SQUAD_SPREAD_H
#define MULTIPLAYER_COOP_SQUAD_SPREAD_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// Where each merc of a group stands when all are sent to one tile. Stock sends every merc
// to the same tile and lets the later ones stop short; a server that checks each order
// needs a free tile for each. Knows no game: `step(from, to, direction)` says whether one
// can walk from a tile to the next, `room(tile)` whether somebody may end up there.
namespace CoopSession
{
// JA2's eight directions, north first and clockwise, as steps in columns and rows.
inline constexpr std::int32_t CoopSpreadColumns[8] = {0, 1, 1, 1, 0, -1, -1, -1};
inline constexpr std::int32_t CoopSpreadRows[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

// Up to `wanted` tiles with room, nearest on foot first, starting with the target itself.
// Never around a wall: only what can be walked to from the target counts.
template <class Step, class Room>
std::vector<std::int32_t> CoopSpreadTiles(std::int32_t target, std::int32_t columns, std::int32_t rows,
	std::size_t wanted, Step&& step, Room&& room, std::size_t farthest = 600)
{
	std::vector<std::int32_t> found;
	if (columns <= 0 || rows <= 0 || target < 0 || target >= columns * rows || !wanted) return found;
	std::vector<std::int32_t> seen{target};
	for (std::size_t at = 0; at < seen.size() && at < farthest && found.size() < wanted; ++at)
	{
		const std::int32_t tile = seen[at];
		if (room(tile)) found.push_back(tile);
		// Straight steps before diagonal ones: a close group, not a cross.
		for (const int direction : {0, 2, 4, 6, 1, 3, 5, 7})
		{
			const std::int32_t column = tile % columns + CoopSpreadColumns[direction];
			const std::int32_t row = tile / columns + CoopSpreadRows[direction];
			if (column < 0 || column >= columns || row < 0 || row >= rows) continue;
			const std::int32_t next = row * columns + column;
			if (std::find(seen.begin(), seen.end(), next) == seen.end() && step(tile, next, direction)) seen.push_back(next);
		}
	}
	return found;
}

// Which merc takes which tile: the first merc the first tile (the one that was clicked);
// whoever already stands on one of the others stays; the rest, nearest first, the rest.
// -1 for whoever is left without one.
inline std::vector<std::int32_t> CoopSpreadMercs(const std::vector<std::int32_t>& stands,
	const std::vector<std::int32_t>& tiles, std::int32_t columns)
{
	std::vector<std::int32_t> given(stands.size(), -1);
	if (stands.empty() || tiles.empty() || columns <= 0) return given;
	std::vector<std::int32_t> open(tiles.begin(),
		tiles.begin() + static_cast<std::ptrdiff_t>((std::min)(tiles.size(), stands.size())));
	given[0] = open.front();
	open.erase(open.begin());
	for (std::size_t i = 1; i < stands.size(); ++i)
	{
		const auto own = std::find(open.begin(), open.end(), stands[i]);
		if (own == open.end()) continue;
		given[i] = *own;
		open.erase(own);
	}
	const auto distance = [&](std::int32_t tile) {
		const std::int32_t across = tile % columns - tiles.front() % columns, down = tile / columns - tiles.front() / columns;
		return (std::max)(across < 0 ? -across : across, down < 0 ? -down : down);
	};
	std::vector<std::size_t> order;
	for (std::size_t i = 1; i < stands.size(); ++i) if (given[i] < 0) order.push_back(i);
	std::stable_sort(order.begin(), order.end(), [&](std::size_t left, std::size_t right) {
		return distance(stands[left]) < distance(stands[right]);
	});
	for (std::size_t i = 0; i < order.size() && i < open.size(); ++i) given[order[i]] = open[i];
	return given;
}

// Stock's formation (HandleMultiSelectionMove): every merc as far from the target as they
// now are from the middle of the group. -1 for a place off the map.
inline std::vector<std::int32_t> CoopFormationTiles(const std::vector<std::int32_t>& stands, std::int32_t target,
	std::int32_t columns, std::int32_t rows)
{
	std::vector<std::int32_t> given(stands.size(), -1);
	if (stands.empty() || columns <= 0 || rows <= 0 || target < 0 || target >= columns * rows) return given;
	std::int32_t left = stands[0] % columns, right = left, top = stands[0] / columns, bottom = top;
	for (const std::int32_t tile : stands)
	{
		left = (std::min)(left, tile % columns); right = (std::max)(right, tile % columns);
		top = (std::min)(top, tile / columns); bottom = (std::max)(bottom, tile / columns);
	}
	const std::int32_t middleColumn = (left + right) / 2, middleRow = (top + bottom) / 2;
	for (std::size_t i = 0; i < stands.size(); ++i)
	{
		const std::int32_t column = target % columns + stands[i] % columns - middleColumn;
		const std::int32_t row = target / columns + stands[i] / columns - middleRow;
		if (column >= 0 && column < columns && row >= 0 && row < rows) given[i] = row * columns + column;
	}
	return given;
}

// A merc who waits until the others have made room. Whoever nobody looked at for longer
// than the whole wait belongs to a player who was away: they don't walk off minutes later.
enum class CoopSquadWait : std::uint8_t { Wait, Try, Forget };
template <class Time, class Duration>
constexpr CoopSquadWait CoopSquadWaitStep(Time now, Time next, Duration limit)
{
	return now < next ? CoopSquadWait::Wait : now - next > limit ? CoopSquadWait::Forget : CoopSquadWait::Try;
}
}

#endif
