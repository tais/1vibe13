#ifndef JA2_COOP_CLIENT_RADAR_POLICY_H
#define JA2_COOP_CLIENT_RADAR_POLICY_H

#include <Multiplayer/CoopInventoryProtocol.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// What stock's radar and overhead map do with the mouse and the keys (Radar
// Screen.cpp, overhead map.cpp, Turn Based Input.cpp), and what the client may
// show on them. Pure, so it is unit-tested without the renderer.

// Stock's NightTime: before 7 in the morning, or 9 in the evening or later.
constexpr bool CoopClientNightAt(std::uint32_t worldSeconds) noexcept
{
	const std::uint32_t hour = worldSeconds / 3600u % 24u;
	return hour < 7 || hour >= 21;
}
// Stock darkens the radar's picture only above ground.
constexpr bool CoopClientRadarNight(bool night, int sectorZ) noexcept
{
	return night && sectorZ == 0;
}

// Stock's RADAR_MAP_BLINK: the selected merc's dot and the marks of items turn
// black and back this often.
inline constexpr std::uint64_t CoopClientRadarBlinkMs = 400;
constexpr bool CoopClientRadarFlash(std::uint64_t now) noexcept
{
	return now / CoopClientRadarBlinkMs % 2 != 0;
}

enum class CoopClientRadarEvent : std::uint8_t
{
	LeftPress,
	LeftRelease,
	RightPress,
	RightRelease,
	// The wheel, or a button that is still down.
	OtherMouse,
	KeyInsert,
	KeyEscape,
	KeyF12,
	// Alt+X leaves the session, whatever is open.
	KeyLeave,
	OtherKey,
	// A release always goes on to whoever waits for one.
	KeyRelease
};

enum class CoopClientRadarAct : std::uint8_t
{
	// Not the radar's: the tactical view may have it.
	PassOn,
	// Stock does nothing with it, and nobody else gets it.
	Swallow,
	CentreOnRadarPoint,
	OpenMap,
	CloseMap,
	CentreOnMapPoint,
	ClearLines,
	ClearLinesAndQueue
};

// The picture of the overhead map is made again when the server's world changed,
// but not more often than this: it draws every tile of the sector.
class CoopClientOverheadPicture
{
public:
	static constexpr std::uint64_t LeastMs = 1000;

	void open(std::uint64_t revision, bool fighting, std::uint64_t now) noexcept
	{
		revision_ = revision;
		fighting_ = fighting;
		drawn_ = now;
	}
	bool stale(std::uint64_t revision, std::uint64_t now) noexcept
	{
		if (revision == revision_ || now - drawn_ < LeastMs) return false;
		revision_ = revision;
		drawn_ = now;
		return true;
	}
	// Stock's game waits while its map is up, and the server's does not: when a
	// fight begins the map goes away, so that nobody misses it.
	bool interrupted(bool fighting) noexcept
	{
		const bool begun = fighting && !fighting_;
		fighting_ = fighting;
		return begun;
	}

private:
	std::uint64_t revision_ = 0, drawn_ = 0;
	bool fighting_ = false;
};

class CoopClientRadarInput
{
public:
	CoopClientRadarAct handle(CoopClientRadarEvent event, bool mapOpen, bool onRadar, bool control, bool alt) noexcept
	{
		using Event = CoopClientRadarEvent;
		using Act = CoopClientRadarAct;
		switch (event)
		{
			case Event::KeyRelease:
			case Event::KeyLeave:
				return Act::PassOn;
			case Event::KeyInsert:
				return mapOpen ? Act::CloseMap : Act::OpenMap;
			case Event::KeyEscape:
				return mapOpen ? Act::CloseMap : Act::PassOn;
			case Event::KeyF12:
				if (mapOpen) return Act::Swallow;
				return control ? Act::ClearLinesAndQueue : alt ? Act::PassOn : Act::ClearLines;
			case Event::OtherKey:
				return mapOpen ? Act::Swallow : Act::PassOn;
			case Event::LeftPress:
				leftTaken_ = mapOpen || onRadar;
				if (!leftTaken_) return Act::PassOn;
				return !onRadar ? Act::Swallow : mapOpen ? Act::CloseMap : Act::CentreOnRadarPoint;
			case Event::RightPress:
				rightTaken_ = mapOpen || onRadar;
				if (!rightTaken_) return Act::PassOn;
				return mapOpen ? Act::CloseMap : Act::OpenMap;
			case Event::LeftRelease:
			{
				// The press this belongs to was the radar's or the map's, and
				// the tactical view never saw it.
				const bool taken = leftTaken_;
				leftTaken_ = false;
				if (mapOpen && !onRadar) return Act::CentreOnMapPoint;
				return mapOpen || onRadar || taken ? Act::Swallow : Act::PassOn;
			}
			case Event::RightRelease:
			{
				const bool taken = rightTaken_;
				rightTaken_ = false;
				return mapOpen || onRadar || taken ? Act::Swallow : Act::PassOn;
			}
			case Event::OtherMouse:
				return mapOpen || onRadar ? Act::Swallow : Act::PassOn;
		}
		return Act::PassOn;
	}

	// Every frame. With the left button down the view follows the mouse over
	// the radar, as stock's MOVE callback has it: only when the mouse moved.
	bool drag(bool leftDown, bool mapOpen, bool onRadar, std::int32_t x, std::int32_t y) noexcept
	{
		const bool moved = x != x_ || y != y_;
		x_ = x;
		y_ = y;
		return moved && leftDown && !mapOpen && onRadar;
	}

private:
	bool leftTaken_ = false, rightTaken_ = false;
	std::int32_t x_ = -1, y_ = -1;
};

// Something the player's team knows to lie on the ground. Item 0: only that
// something lies there.
struct CoopClientKnownItem
{
	std::int32_t grid = -1;
	std::uint8_t level = 0, count = 0;
	std::uint16_t item = 0;

	friend bool operator==(const CoopClientKnownItem& a, const CoopClientKnownItem& b) noexcept
	{
		return a.grid == b.grid && a.level == b.level && a.count == b.count && a.item == b.item;
	}
};

// From what the server tells the owner of each merc: the places with loot near
// that merc, and by name what lies within the merc's reach. Two mercs beside one
// pile name it once. `seen` is what the whole team sees lying about, as the sector's
// picture has it: the first few of every pile.
inline void CollectCoopClientKnownItems(const CoopSession::CoopOwnerInventorySnapshot* const* owners,
	std::size_t ownerCount, std::uint16_t columns, std::uint16_t rows, const std::vector<CoopClientKnownItem>& seen,
	std::vector<CoopClientKnownItem>& output)
{
	output.clear();
	std::vector<TacticalWorldItemId> named;
	const auto level = [](std::int8_t value) noexcept { return static_cast<std::uint8_t>(value); };
	for (std::size_t index = 0; index < ownerCount; ++index)
	{
		const CoopSession::CoopOwnerInventorySnapshot* const owner = owners[index];
		if (owner == nullptr) continue;
		for (const CoopSession::CoopGroundItemSummary& ground : owner->groundItems)
		{
			if (owner->groundLevel < 0 || owner->groundLevel > 1 || ground.summary.item == 0 ||
				std::find(named.begin(), named.end(), ground.id) != named.end()) continue;
			const std::int32_t grid =
				CoopSession::CoopGroundReachGrid(owner->groundGrid, ground.reach, columns, rows);
			if (grid < 0) continue;
			named.push_back(ground.id);
			output.push_back({grid, level(owner->groundLevel), ground.summary.count, ground.summary.item});
		}
	}
	const std::size_t inReach = output.size();
	for (const CoopClientKnownItem& item : seen)
	{
		// What a merc stands beside is listed whole already.
		const auto same = [&item](const CoopClientKnownItem& known) noexcept {
			return known.grid == item.grid && known.level == item.level;
		};
		if (std::none_of(output.begin(), output.begin() + static_cast<std::ptrdiff_t>(inReach), same)) output.push_back(item);
	}
	for (std::size_t index = 0; index < ownerCount; ++index)
	{
		const CoopSession::CoopOwnerInventorySnapshot* const owner = owners[index];
		if (owner == nullptr) continue;
		for (const CoopSession::CoopNearbyLootMarker& marker : owner->nearbyLoot)
		{
			if (marker.level < 0 || marker.level > 1 || marker.grid < 0) continue;
			// A place with a name has its dot already.
			const auto same = [&marker, &level](const CoopClientKnownItem& known) noexcept {
				return known.grid == marker.grid && known.level == level(marker.level);
			};
			if (std::any_of(output.begin(), output.end(), same)) continue;
			output.push_back({marker.grid, level(marker.level), 0, 0});
		}
	}
}

#endif
