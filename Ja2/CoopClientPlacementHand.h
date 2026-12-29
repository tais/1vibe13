#ifndef COOP_CLIENT_PLACEMENT_HAND_H
#define COOP_CLIENT_PLACEMENT_HAND_H

#include <Multiplayer/CoopPlacement.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// Who is in the player's hand on stock's placement screen, and what its buttons do with
// that (gubDefaultButton, gbSelectedMercID and SelectNextUnplacedUnit in Tactical Placement
// GUI.cpp). A player moves only their own mercs: for them the others are placed already.
namespace CoopPlacementWindow
{
using Mercs = std::vector<CoopSession::CoopPlacementMerc>;
using Tiles = std::vector<std::int32_t>;

enum class Button : std::uint8_t { Clear, Spread, Group, Done };
inline constexpr std::size_t Buttons = 4;

struct Hand
{
	enum class Mode : std::uint8_t { Clear, Spread, Group };
	// The button used last, kept for the next battle.
	Mode mode = Mode::Clear;
	int selected = -1, highlighted = -1;
	bool everybodyPlaced = false;

	bool group() const noexcept { return mode == Mode::Group; }
	// Whose side of the map is shown.
	int cursor() const noexcept { return highlighted >= 0 ? highlighted : selected; }
};

inline bool Mine(const Mercs& mercs, int merc) noexcept
{
	return merc >= 0 && static_cast<std::size_t>(merc) < mercs.size() && mercs[static_cast<std::size_t>(merc)].mine;
}
inline int FirstOwn(const Mercs& mercs) noexcept
{
	for (std::size_t i = 0; i < mercs.size(); ++i)
		if (mercs[i].mine) return static_cast<int>(i);
	return -1;
}
// From this merc on, and round to it again; -1 = everybody stands somewhere.
inline int NextUnplaced(const Mercs& mercs, const Tiles& tiles, int from) noexcept
{
	const std::size_t count = (std::min)(mercs.size(), tiles.size());
	const std::size_t first = from > 0 ? static_cast<std::size_t>(from) : 0;
	for (std::size_t i = 0; i < count; ++i)
	{
		const std::size_t merc = (first + i) % count;
		if (mercs[merc].mine && tiles[merc] == CoopSession::NoCoopPlacement) return static_cast<int>(merc);
	}
	return -1;
}
inline bool OwnPlaced(const Mercs& mercs, const Tiles& tiles) noexcept
{
	return FirstOwn(mercs) >= 0 && NextUnplaced(mercs, tiles, 0) < 0;
}
// Whether this merc moves, or lights up, together with that one.
inline bool GoesWith(const Hand& hand, const Mercs& mercs, int merc, int with) noexcept
{
	if (!Mine(mercs, merc) || !Mine(mercs, with)) return merc >= 0 && merc == with;
	return merc == with || (hand.group() &&
		mercs[static_cast<std::size_t>(merc)].group == mercs[static_cast<std::size_t>(with)].group);
}

// The screen opens. True: stock spreads everybody at once, as it did the last time.
inline bool Open(Hand& hand, const Mercs& mercs, const Tiles& tiles) noexcept
{
	hand.selected = hand.highlighted = -1;
	hand.everybodyPlaced = false;
	bool placed = false;
	for (std::size_t i = 0; i < mercs.size() && i < tiles.size(); ++i)
		placed = placed || (mercs[i].mine && tiles[i] != CoopSession::NoCoopPlacement);
	if (hand.mode == Hand::Mode::Spread && !placed) return FirstOwn(mercs) >= 0;
	hand.selected = NextUnplaced(mercs, tiles, 0);
	hand.everybodyPlaced = hand.selected < 0;
	return false;
}
inline void PressClear(Hand& hand, const Mercs& mercs) noexcept
{
	hand.mode = Hand::Mode::Clear;
	hand.selected = FirstOwn(mercs);
	hand.everybodyPlaced = false;
}
inline void PressSpread(Hand& hand) noexcept
{
	hand.mode = Hand::Mode::Spread;
	hand.selected = -1;
}
inline void PressGroup(Hand& hand, const Mercs& mercs) noexcept
{
	if (hand.group()) { hand.mode = Hand::Mode::Clear; return; }
	hand.mode = Hand::Mode::Group;
	hand.selected = FirstOwn(mercs);
}
// Somebody was put down: whoever stands nowhere yet comes next.
inline void Placed(Hand& hand, const Mercs& mercs, const Tiles& tiles) noexcept
{
	if (hand.selected < 0) return;
	const int next = NextUnplaced(mercs, tiles, hand.selected);
	if (next >= 0) { hand.selected = next; return; }
	if (hand.everybodyPlaced) return;
	hand.everybodyPlaced = true;
	hand.selected = -1;
}

// The faces in the panel, two a column; with more mercs it scrolls a column at a time.
constexpr int FacesShown(int width) noexcept { return width < 800 ? 20 : width < 1024 ? 26 : 34; }
inline int ScrollFaces(int first, int count, int shown, bool forward) noexcept
{
	if (forward)
	{
		if (first >= count - shown) return first;
		return first + (first + shown >= count - 1 ? 1 : 2);
	}
	return first <= 1 ? 0 : first - 2;
}
// A click on the slider's bar, `slider` wide itself.
inline int FaceAtSlider(int offset, int width, int slider, int count, int shown) noexcept
{
	const int hidden = count - shown;
	if (hidden <= 0 || offset < slider / 2) return 0;
	if (offset >= width - slider / 2) return hidden;
	const int range = width - slider;
	return (std::min)(hidden, ((offset - slider / 2) * hidden + range / 2) / range);
}

// Which part of a large map the small picture shows: how far its corner lies from the corner
// a map of the usual size has (giXA, giYA in overhead map.cpp).
struct View
{
	std::int32_t column = 0, row = 0;
	std::int32_t x = 0, y = 0, width = 640, height = 320;
	// The large picture of a large map, on a large screen.
	bool whole = false;

	bool over(std::int32_t atX, std::int32_t atY) const noexcept
	{
		return atX > x && atX < x + width && atY > y && atY < y + height;
	}
};
// The tile under a point of the picture; -1 beside the map. `lower` is how much further down
// the point would be if the ground there were flat.
inline std::int32_t TileUnder(const CoopSession::CoopPlacementWorld& world, const View& view, std::int32_t x, std::int32_t y,
	std::int32_t lower = 0) noexcept
{
	constexpr std::int32_t Pixel = CoopSession::CoopPlacementWorld::Pixel;
	const auto tile = world.tileAt({(x - view.x) * Pixel, (y - view.y) * Pixel + lower});
	const std::int32_t column = tile.x + view.column, row = tile.y + view.row;
	return column < 0 || row < 0 || column >= world.columns || row >= world.rows ? CoopSession::NoCoopPlacement
		: row * world.columns + column;
}
// Where a tile is in the picture; false when it shows another part.
inline bool PointOfTile(const CoopSession::CoopPlacementWorld& world, const View& view, std::int32_t tile,
	CoopSession::CoopPlacementPoint& point) noexcept
{
	if (!world.contains(tile)) return false;
	const auto at = world.pointOf(tile % world.columns - view.column, tile / world.columns - view.row);
	if (at.x < 0 || at.y < 0 || (!view.whole && (at.x > 3160 || at.y > 1540))) return false;
	point = {view.x + at.x / 5 + 5, view.y + at.y / 5 + 5};
	return true;
}

// The part of the picture that is hatched: everything but the strip this side comes from.
struct Hatch { std::int32_t left = 0, top = 0, right = 0, bottom = 0; };
inline Hatch HatchFor(const CoopSession::CoopPlacementWorld& world, const View& view, CoopSession::CoopPlacementSide side,
	std::int32_t deeper) noexcept
{
	using Side = CoopSession::CoopPlacementSide;
	constexpr std::int32_t Strip = CoopSession::CoopPlacementWorld::Strip;
	Hatch hatch{view.x + 1, view.y + 1, view.x + (view.whole ? 1434 : 634), view.y + (view.whole ? 716 : 318)};
	auto corner = world.pointOf(view.column, view.row + world.rows / 2);
	corner.x += 20; corner.y += 35; // stock's correction for what cannot be seen
	std::int32_t strip = 0;
	switch (side)
	{
		case Side::North: strip = view.whole ? Strip / 5 : corner.y <= Strip ? (Strip - corner.y) / 5 + deeper / 5 : 0; hatch.top += strip; break;
		case Side::East: strip = corner.x + 3160 - (world.width() - Strip);
			hatch.right -= view.whole ? Strip / 5 : strip >= 0 ? strip / 5 + deeper / 5 : 0; break;
		case Side::South: strip = corner.y + 1540 - (world.height() - Strip);
			hatch.bottom -= view.whole ? Strip / 5 : strip >= 0 ? strip / 5 + deeper / 5 : 0; break;
		case Side::West: strip = view.whole ? Strip / 5 : corner.x <= Strip ? (Strip - corner.x) / 5 + deeper / 5 : 0; hatch.left += strip; break;
		case Side::Center: break;
	}
	return hatch;
}
}

#endif
