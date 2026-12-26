#ifndef MULTIPLAYER_COOP_PLACEMENT_H
#define MULTIPLAYER_COOP_PLACEMENT_H

#include "CoopBook.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

// Stock's placement screen before a battle (Tactical Placement GUI.cpp) for every player,
// over the shared book (CoopBook.h). The sector is not entered yet: the server keeps the
// place every merc was given, a client shows stock's overhead map and panel from two pages:
//   the squad   the sector and who is placed, written again when a merc changes hands
//   the places  where they stand, and who is ready
// The chapter is empty while nobody is placed.
namespace CoopSession
{
inline constexpr std::uint8_t CoopPlacementSquadPage = 0;
inline constexpr std::uint8_t CoopPlacementPlacesPage = 1;

inline constexpr std::size_t MaximumCoopPlacementMercs = 128;
inline constexpr std::size_t MaximumCoopPlacementName = 16;
inline constexpr std::size_t MaximumCoopPlacementMap = 40;
inline constexpr std::int32_t NoCoopPlacement = -1;

// Where a merc comes from, in the order of stock's insertion codes; Center only in an ambush.
enum class CoopPlacementSide : std::uint8_t { North, East, South, West, Center, Last = Center };

struct CoopPlacementMerc
{
	std::uint16_t slot = 0;
	std::uint32_t incarnation = 0;
	CoopPlacementSide side = CoopPlacementSide::North;
	// The squad they travel with: stock's Group button places it at once.
	std::uint8_t group = 0;
	std::uint8_t face = 0;
	bool imp = false;
	// The reader's own merc, or one they lead while its player is away.
	bool mine = false;
	std::uint8_t life = 0, lifeMax = 0, bleeding = 0, breathMax = 0, morale = 0;
	std::wstring name;
	bool operator==(const CoopPlacementMerc& other) const
	{
		return std::tie(slot, incarnation, side, group, face, imp, mine, life, lifeMax, bleeding, breathMax, morale, name) ==
			std::tie(other.slot, other.incarnation, other.side, other.group, other.face, other.imp, other.mine, other.life, other.lifeMax, other.bleeding, other.breathMax, other.morale, other.name);
	}
};
struct CoopPlacementSquad
{
	// The battle the pre-battle panel showed: every order has to repeat it. Never 0.
	std::uint64_t battle = 0;
	std::uint8_t x = 0, y = 0;
	// The file of the sector's map, and the light it lies in (1 brightest .. 15).
	std::string map;
	std::uint8_t light = 1;
	bool night = false;
	// An ambush: everybody stands around this tile, nearer than so many tiles.
	std::int32_t center = NoCoopPlacement;
	std::uint16_t radius = 0;
	// How much deeper than stock's strip they may be placed, for each side.
	std::array<std::uint16_t, 4> deeper{};
	std::vector<CoopPlacementMerc> mercs;
	bool operator==(const CoopPlacementSquad& other) const
	{
		return std::tie(battle, x, y, map, light, night, center, radius, deeper, mercs) ==
			std::tie(other.battle, other.x, other.y, other.map, other.light, other.night, other.center, other.radius, other.deeper, other.mercs);
	}
};
struct CoopPlacementPlaces
{
	std::uint64_t battle = 0;
	// The reader pressed Done, and whether anybody did not.
	bool done = false, waiting = false;
	// After the first Done: the battle begins without the others after so many seconds.
	std::uint16_t seconds = 0;
	// Each merc's tile, in the order of the squad; NoCoopPlacement = not placed.
	std::vector<std::int32_t> tiles;
	bool operator==(const CoopPlacementPlaces& other) const
	{
		return std::tie(battle, done, waiting, seconds, tiles) ==
			std::tie(other.battle, other.done, other.waiting, other.seconds, other.tiles);
	}
};

// The orders: the pre-battle panel's Go to Sector, a click on the map, stock's buttons.
enum class CoopPlacementOrder : std::uint8_t { Begin = 0, Place = 1, PlaceGroup = 2, Spread = 3, Clear = 4, Done = 5, Last = Done };
constexpr std::uint16_t CoopPlacementOrderKind(CoopPlacementOrder order) noexcept
{
	return CoopBookOrderKind(CoopBookChapter::Placement, static_cast<unsigned>(order));
}
struct CoopPlacementRequest
{
	std::uint64_t battle = 0;
	// Place and PlaceGroup only: the merc, or one of the group, and the tile that was clicked.
	std::uint16_t slot = 0;
	std::uint32_t incarnation = 0;
	std::int32_t tile = NoCoopPlacement;
	bool operator==(const CoopPlacementRequest& other) const
	{
		return std::tie(battle, slot, incarnation, tile) ==
			std::tie(other.battle, other.slot, other.incarnation, other.tile);
	}
};
constexpr bool CoopPlacementOrderNamesTile(CoopPlacementOrder order) noexcept
{
	return order == CoopPlacementOrder::Place || order == CoopPlacementOrder::PlaceGroup;
}

// A name from the network that is opened as a file: only what a sector's map is called.
inline bool ValidCoopPlacementMap(const std::string& map) noexcept
{
	if (map.empty() || map.size() > MaximumCoopPlacementMap || map.front() == '.') return false;
	for (const char character : map)
		if (!((character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
			(character >= '0' && character <= '9') || character == '_' || character == '-' || character == '.')) return false;
	return map.find("..") == std::string::npos;
}

inline void WriteCoopPlacementSquad(CoopBookWriter& to, const CoopPlacementSquad& squad)
{
	to.u64(squad.battle); to.u8(squad.x); to.u8(squad.y);
	to.u8(static_cast<std::uint8_t>(squad.map.size()));
	for (const char character : squad.map) to.u8(static_cast<std::uint8_t>(character));
	to.u8(squad.light); to.flag(squad.night); to.i32(squad.center); to.u16(squad.radius);
	for (const std::uint16_t deeper : squad.deeper) to.u16(deeper);
	to.u16(static_cast<std::uint16_t>(squad.mercs.size()));
	for (const auto& merc : squad.mercs)
	{
		to.u16(merc.slot); to.u32(merc.incarnation); to.u8(static_cast<std::uint8_t>(merc.side)); to.u8(merc.group);
		to.u8(merc.face); to.flag(merc.imp); to.flag(merc.mine);
		to.u8(merc.life); to.u8(merc.lifeMax); to.u8(merc.bleeding); to.u8(merc.breathMax); to.u8(merc.morale);
		to.text(merc.name.c_str(), MaximumCoopPlacementName);
	}
}
// False for anything a server of ours would not write; then the output is worthless.
inline bool ReadCoopPlacementSquad(CoopBookReader& from, CoopPlacementSquad& squad)
{
	squad = {};
	squad.battle = from.u64(); squad.x = from.u8(); squad.y = from.u8();
	const std::size_t length = from.u8();
	if (!from.ok() || length > MaximumCoopPlacementMap) return false;
	for (std::size_t i = 0; i < length; ++i) squad.map.push_back(static_cast<char>(from.u8()));
	squad.light = from.u8(); squad.night = from.flag(); squad.center = from.i32(); squad.radius = from.u16();
	for (std::uint16_t& deeper : squad.deeper) deeper = from.u16();
	const std::size_t mercs = from.count(18);
	if (!squad.battle || squad.x < 1 || squad.x > 16 || squad.y < 1 || squad.y > 16 || !ValidCoopPlacementMap(squad.map) ||
		squad.light < 1 || squad.light > 15 || squad.center < NoCoopPlacement || !mercs || mercs > MaximumCoopPlacementMercs) return false;
	squad.mercs.resize(mercs);
	for (auto& merc : squad.mercs)
	{
		merc.slot = from.u16(); merc.incarnation = from.u32();
		const std::uint8_t side = from.u8();
		if (side > static_cast<std::uint8_t>(CoopPlacementSide::Last)) return false;
		merc.side = static_cast<CoopPlacementSide>(side);
		// Stock's ambush has everybody in the middle, and nothing else has anybody there.
		if ((merc.side == CoopPlacementSide::Center) != (squad.center != NoCoopPlacement)) return false;
		merc.group = from.u8(); merc.face = from.u8(); merc.imp = from.flag(); merc.mine = from.flag();
		merc.life = from.u8(); merc.lifeMax = from.u8(); merc.bleeding = from.u8(); merc.breathMax = from.u8(); merc.morale = from.u8();
		merc.name = from.text(MaximumCoopPlacementName);
	}
	return from.done();
}

inline void WriteCoopPlacementPlaces(CoopBookWriter& to, const CoopPlacementPlaces& places)
{
	to.u64(places.battle); to.flag(places.done); to.flag(places.waiting); to.u16(places.seconds);
	to.u16(static_cast<std::uint16_t>(places.tiles.size()));
	for (const std::int32_t tile : places.tiles) to.i32(tile);
}
inline bool ReadCoopPlacementPlaces(CoopBookReader& from, CoopPlacementPlaces& places)
{
	places = {};
	places.battle = from.u64(); places.done = from.flag(); places.waiting = from.flag(); places.seconds = from.u16();
	const std::size_t count = from.count(4);
	if (!places.battle || count > MaximumCoopPlacementMercs) return false;
	places.tiles.resize(count);
	for (std::int32_t& tile : places.tiles)
		if ((tile = from.i32()) < NoCoopPlacement) return false;
	return from.done();
}
inline bool CoopPlacementPlacesFit(const CoopPlacementSquad& squad, const CoopPlacementPlaces& places) noexcept
{
	return squad.battle == places.battle && squad.mercs.size() == places.tiles.size();
}

inline void WriteCoopPlacementRequest(CoopBookWriter& to, CoopPlacementOrder order, const CoopPlacementRequest& request)
{
	to.u64(request.battle);
	if (!CoopPlacementOrderNamesTile(order)) return;
	to.u16(request.slot); to.u32(request.incarnation); to.i32(request.tile);
}
inline bool ReadCoopPlacementRequest(CoopBookReader& from, CoopPlacementOrder order, CoopPlacementRequest& request) noexcept
{
	request = {};
	request.battle = from.u64();
	if (CoopPlacementOrderNamesTile(order))
	{
		request.slot = from.u16(); request.incarnation = from.u32(); request.tile = from.i32();
		if (request.tile < 0) return false;
	}
	return from.done() && request.battle;
}

// Where a tile lies on stock's overhead map. The renderer's own numbers belong to a loaded
// sector (InitRenderParams), and neither side has one yet: these are the same, from the
// size of the map alone.
struct CoopPlacementPoint
{
	std::int32_t x = 0, y = 0;
	constexpr bool operator==(const CoopPlacementPoint& other) const noexcept { return x == other.x && y == other.y; }
};
struct CoopPlacementWorld
{
	static constexpr std::int32_t Cell = 10, Roof = 50, Pixel = 5;
	// Stock's PLACEMENT_OFFSET: the strip along the edge the mercs come from.
	static constexpr std::int32_t Strip = 150;

	std::int32_t columns = 160, rows = 160;

	constexpr bool contains(std::int32_t tile) const noexcept { return tile >= 0 && tile < columns * rows; }
	constexpr std::int32_t centerX() const noexcept { return rows / 2 * Cell; }
	constexpr std::int32_t centerY() const noexcept { return columns / 2 * Cell; }
	constexpr std::int32_t left() const noexcept { return 2 * Cell - 2 * (rows / 2 * Cell); }
	constexpr std::int32_t top() const noexcept { return Cell + rows / 2 * Cell + Roof; }
	constexpr std::int32_t width() const noexcept { return 2 * (columns / 2 * Cell) - 2 * Cell - left(); }
	constexpr std::int32_t height() const noexcept
	{
		return columns * Cell + rows / 2 * Cell - (columns / 2 * Cell + Cell + Roof);
	}
	// GetWorldXYAbsoluteScreenXY and GetFromAbsoluteScreenXYWorldXY, in tiles.
	constexpr CoopPlacementPoint pointOf(std::int32_t column, std::int32_t row) const noexcept
	{
		const std::int32_t acrossX = column * Cell - centerX(), acrossY = row * Cell - centerY();
		return {2 * acrossX - 2 * acrossY + 2 * centerX() - 2 * centerY() - left(),
			acrossX + acrossY + centerX() + centerY() + Roof / 2 - top()};
	}
	constexpr CoopPlacementPoint tileAt(CoopPlacementPoint point) const noexcept
	{
		const std::int32_t acrossX = point.x - (2 * centerX() - 2 * centerY()) + left();
		const std::int32_t acrossY = point.y - (centerX() + centerY() + Roof / 2) + top();
		return {((acrossX + 2 * acrossY) / 4 + centerX()) / Cell, ((2 * acrossY - acrossX) / 4 + centerY()) / Cell};
	}
	// Whether stock's placement takes a click on this tile for somebody from that side
	// (TacticalPlacementHandle's gfValidCursor).
	constexpr bool inStrip(CoopPlacementSide side, std::int32_t deeper, std::int32_t tile) const noexcept
	{
		if (!contains(tile)) return false;
		const CoopPlacementPoint point = pointOf(tile % columns, tile / columns);
		const std::int32_t strip = Strip + deeper;
		switch (side)
		{
			case CoopPlacementSide::North: return point.y <= strip;
			case CoopPlacementSide::East: return point.x >= width() - strip;
			case CoopPlacementSide::South: return point.y >= height() - strip;
			case CoopPlacementSide::West: return point.x <= strip;
			case CoopPlacementSide::Center: break;
		}
		return false;
	}
	bool inAmbush(std::int32_t center, std::int32_t radius, std::int32_t tile) const noexcept
	{
		if (!contains(center) || !contains(tile)) return false;
		const std::int32_t across = tile % columns - center % columns, down = tile / columns - center / columns;
		return static_cast<std::int32_t>(std::sqrt(static_cast<double>(across * across + down * down))) < radius; // PythSpacesAway
	}
};
// Stock tests the place under the mouse, but takes the tile there whose ground is seen: on a
// hill another one, further down. So much further the server takes a click.
inline constexpr std::int32_t CoopPlacementHill = 200;
inline bool CoopPlacementAllowed(const CoopPlacementWorld& world, const CoopPlacementSquad& squad, CoopPlacementSide side,
	std::int32_t tile, std::int32_t hill = 0) noexcept
{
	return side == CoopPlacementSide::Center ? world.inAmbush(squad.center, squad.radius, tile)
		: world.inStrip(side, squad.deeper[static_cast<std::size_t>(side)] + hill, tile);
}
// Stock's FindClosestMapEdgepoint: the nearest of a map's entry points nobody stands on.
inline std::int32_t NearestCoopPlacement(const CoopPlacementWorld& world, const std::vector<std::int32_t>& points,
	const std::vector<std::int32_t>& taken, std::int32_t tile) noexcept
{
	std::int32_t best = NoCoopPlacement, distance = 0x0FFFFFFF;
	for (const std::int32_t point : points)
	{
		if (!world.contains(point)) continue;
		bool free = true;
		for (const std::int32_t other : taken) free = free && other != point;
		const std::int32_t across = tile % world.columns - point % world.columns, down = tile / world.columns - point / world.columns;
		const std::int32_t away = across * across + down * down;
		if (!free || away > distance) continue;
		distance = away;
		best = point;
	}
	return best;
}
}

#endif
