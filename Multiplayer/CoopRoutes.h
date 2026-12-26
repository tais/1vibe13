#ifndef MULTIPLAYER_COOP_ROUTES_H
#define MULTIPLAYER_COOP_ROUTES_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/StrategicGroup.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// The shared book's chapter Routes: who can be sent over the strategic map, the ways
// they have, and the militia of the towns.
//
// Page 0: the team's squads on foot and its cars with their whole remaining way, and
// everybody who can be asked to go, with stock's reason why not (a car itself too, for
// one with nobody in it). Page 1: the towns' militia. Skyrider flies on orders of his own
// (CoopVehicles.h).
//
// Orders: a new way for squads (an empty one ends it), mercs who part from their squad
// before they go, and the militia of one town spread anew.
namespace CoopSession
{
inline constexpr std::uint8_t CoopRoutesPage = 0;
inline constexpr std::uint8_t CoopTownMilitiaPage = 1;
inline constexpr std::uint16_t CoopRouteOrderKind = CoopBookOrderKind(CoopBookChapter::Routes, 0);
inline constexpr std::uint16_t CoopSquadSplitOrderKind = CoopBookOrderKind(CoopBookChapter::Routes, 1);
inline constexpr std::uint16_t CoopTownMilitiaOrderKind = CoopBookOrderKind(CoopBookChapter::Routes, 2);

// The longest route, the squad's own sector included (a travel order's own limit).
inline constexpr std::size_t MaximumCoopRouteSectors = 64;
inline constexpr std::size_t MaximumCoopRouteSquads = 255;
inline constexpr std::size_t MaximumCoopRouteMercs = 260;
// On page 0 all together; squads past that show their next sector only.
inline constexpr std::size_t MaximumCoopRoutePageSectors = 4096;
inline constexpr std::size_t MaximumCoopRouteOrderSquads = 40;
inline constexpr std::size_t MaximumCoopSplitMercs = 140;
inline constexpr std::size_t MaximumCoopSplitVehicles = 32;
inline constexpr std::size_t MaximumCoopMilitiaTowns = 32;
inline constexpr std::size_t MaximumCoopTownSectors = 36;
inline constexpr std::size_t CoopTownMilitiaRanks = 3;

// A surface sector in one byte, as stock's SECTOR.
struct CoopRouteSector
{
	std::uint8_t x = 0, y = 0;

	bool valid() const noexcept { return x >= 1 && x <= 16 && y >= 1 && y <= 16; }
	std::uint8_t packed() const noexcept { return static_cast<std::uint8_t>((y - 1u) * 16u + (x - 1u)); }
	static CoopRouteSector Unpacked(std::uint8_t value) noexcept
	{
		return {static_cast<std::uint8_t>(value % 16u + 1u), static_cast<std::uint8_t>(value / 16u + 1u)};
	}
	// Strategic movement crosses one sector edge at a time.
	bool beside(CoopRouteSector other) const noexcept
	{
		const int dx = static_cast<int>(x) - other.x, dy = static_cast<int>(y) - other.y;
		return dx * dx + dy * dy == 1;
	}
	friend bool operator==(CoopRouteSector a, CoopRouteSector b) noexcept { return a.x == b.x && a.y == b.y; }
	friend bool operator!=(CoopRouteSector a, CoopRouteSector b) noexcept { return !(a == b); }
};

// Why stock's map does not let somebody travel (CanCharacterMoveInStrategic).
inline constexpr std::int8_t CoopRouteMayTravel = -2;
inline constexpr std::int8_t CoopRouteNoReason = -1;      // stock says nothing
inline constexpr std::int8_t MaximumCoopRouteReason = 49; // else a place in pMapErrorString

struct CoopRouteLeg
{
	CoopRouteSector sector;
	std::uint16_t minutes = 0; // from the one before
};

struct CoopRouteSquad
{
	StrategicGroupId group{};
	// This player may send them: their own mercs, or a squad both have mercs in.
	bool mayOrder = false;
	bool onTheRoad = false;
	// The sector they stand in or left last, then their way. Without one, only the first.
	std::vector<CoopRouteLeg> way;
};

struct CoopRouteMerc
{
	TacticalEntityId actor{};
	// This player may take them out of their squad.
	bool mayTake = false;
	std::int8_t reason = CoopRouteMayTravel;
};

struct CoopRoutesOnMap
{
	std::vector<CoopRouteSquad> squads;
	std::vector<CoopRouteMerc> mercs;

	const CoopRouteSquad* squad(StrategicGroupId group) const noexcept
	{
		const auto found = std::find_if(squads.begin(), squads.end(),
			[&](const CoopRouteSquad& candidate) { return candidate.group == group; });
		return found == squads.end() ? nullptr : &*found;
	}
	const CoopRouteMerc* merc(TacticalEntityId actor) const noexcept
	{
		const auto found = std::find_if(mercs.begin(), mercs.end(),
			[&](const CoopRouteMerc& candidate) { return candidate.actor == actor; });
		return found == mercs.end() ? nullptr : &*found;
	}
};

struct CoopTownMilitiaSector
{
	CoopRouteSector sector;
	bool training = false;     // MilitiaTrainingAllowedInSector: the box opens from here
	bool peaceful = false;     // SectorOursAndPeaceful: militia may come and go
	bool controlled = false;   // counts for stock's Auto (GetTownSectorsUnderControl)
	std::uint8_t onTheMove = 0; // militia here that take up room but do not belong to the town
	std::array<std::uint8_t, CoopTownMilitiaRanks> count{}; // green, regular, elite

	unsigned total() const noexcept { return 0u + count[0] + count[1] + count[2]; }
};

struct CoopTownMilitia
{
	std::uint8_t town = 0;
	// The upper left sector of stock's town map (GetBaseSectorForCurrentTown).
	std::uint8_t base = 0;
	bool fighting = false; // CanRedistributeMilitiaInSector says no: a fight in or beside it
	std::vector<CoopTownMilitiaSector> sectors;
};

struct CoopTownsMilitia
{
	std::uint16_t mostPerSector = 0; // iMaxMilitiaPerSector
	std::vector<CoopTownMilitia> towns;
	// SAM sites the team knows outside the towns: stock says their militia stay.
	std::vector<CoopRouteSector> samSites;
};

struct CoopRouteOrder
{
	std::vector<StrategicGroupId> groups;
	// Where the player saw them: a squad that is elsewhere by now needs another look.
	CoopRouteSector from;
	bool onTheRoad = false;
	// The new way. Two that do not touch leave the way between them to the server.
	std::vector<CoopRouteSector> stops;
};

// Stock's move box (HandleMoveoutOfSectorMovementTroops).
struct CoopSquadSplitOrder
{
	CoopRouteSector sector;
	std::vector<std::uint8_t> squads;      // the squads marked to go
	std::vector<std::uint8_t> vehicles;    // and the vehicles, by their number
	std::vector<TacticalEntityId> going;   // the mercs marked to go
};

struct CoopTownMilitiaOrder
{
	std::uint8_t town = 0;
	// Nobody disbands militia by accident: the player answered stock's question.
	bool disband = false;
	struct Row
	{
		CoopRouteSector sector;
		// As the player saw it, and as they want it.
		std::array<std::uint8_t, CoopTownMilitiaRanks> before{}, count{};
	};
	std::vector<Row> rows;
};

namespace CoopRoutesDetail
{
inline void Sector(CoopBookWriter& out, CoopRouteSector sector) { out.u8(sector.packed()); }
inline CoopRouteSector Sector(CoopBookReader& in) noexcept { return CoopRouteSector::Unpacked(in.u8()); }
inline void Group(CoopBookWriter& out, StrategicGroupId group) { out.u8(group.slot); out.u32(group.incarnation); }
inline StrategicGroupId Group(CoopBookReader& in) noexcept
{
	StrategicGroupId group;
	group.slot = in.u8(); group.incarnation = in.u32();
	return group;
}
inline void Actor(CoopBookWriter& out, TacticalEntityId actor) { out.u16(actor.slot); out.u32(actor.incarnation); }
inline TacticalEntityId Actor(CoopBookReader& in) noexcept
{
	TacticalEntityId actor;
	actor.slot = in.u16(); actor.incarnation = in.u32();
	return actor;
}
}

inline void WriteCoopRoutes(const CoopRoutesOnMap& value, CoopBookWriter& out)
{
	using namespace CoopRoutesDetail;
	const std::size_t squads = (std::min)(value.squads.size(), MaximumCoopRouteSquads);
	const std::size_t mercs = (std::min)(value.mercs.size(), MaximumCoopRouteMercs);
	std::size_t room = MaximumCoopRoutePageSectors;
	out.u16(static_cast<std::uint16_t>(squads));
	for (std::size_t i = 0; i < squads; ++i)
	{
		const CoopRouteSquad& squad = value.squads[i];
		Group(out, squad.group);
		out.flag(squad.mayOrder);
		out.flag(squad.onTheRoad);
		std::size_t way = (std::min)(squad.way.size(), MaximumCoopRouteSectors);
		if (way > room) way = (std::min)(way, std::size_t(2));
		room -= (std::min)(room, way);
		out.u16(static_cast<std::uint16_t>(way));
		for (std::size_t j = 0; j < way; ++j) { Sector(out, squad.way[j].sector); out.u16(squad.way[j].minutes); }
	}
	out.u16(static_cast<std::uint16_t>(mercs));
	for (std::size_t i = 0; i < mercs; ++i)
	{
		Actor(out, value.mercs[i].actor);
		out.flag(value.mercs[i].mayTake);
		out.i8(value.mercs[i].reason);
	}
}

inline bool ReadCoopRoutes(const std::vector<std::uint8_t>& bytes, CoopRoutesOnMap& output)
{
	using namespace CoopRoutesDetail;
	CoopBookReader in(bytes);
	CoopRoutesOnMap value;
	const std::size_t squads = in.count(9);
	if (squads > MaximumCoopRouteSquads) return false;
	for (std::size_t i = 0; i < squads && in.ok(); ++i)
	{
		CoopRouteSquad squad;
		squad.group = Group(in);
		squad.mayOrder = in.flag();
		squad.onTheRoad = in.flag();
		const std::size_t way = in.count(3);
		if (!squad.group.valid() || !way || way > MaximumCoopRouteSectors) return false;
		for (std::size_t j = 0; j < way; ++j)
		{
			CoopRouteLeg leg;
			leg.sector = Sector(in);
			leg.minutes = in.u16();
			if (j && !leg.sector.beside(squad.way.back().sector)) return false;
			squad.way.push_back(leg);
		}
		value.squads.push_back(std::move(squad));
	}
	const std::size_t mercs = in.count(8);
	if (mercs > MaximumCoopRouteMercs) return false;
	for (std::size_t i = 0; i < mercs && in.ok(); ++i)
	{
		CoopRouteMerc merc;
		merc.actor = Actor(in);
		merc.mayTake = in.flag();
		merc.reason = in.i8();
		if (!merc.actor.valid() || merc.reason < CoopRouteMayTravel || merc.reason > MaximumCoopRouteReason) return false;
		value.mercs.push_back(merc);
	}
	if (!in.done()) return false;
	output = std::move(value);
	return true;
}

inline void WriteCoopTownsMilitia(const CoopTownsMilitia& value, CoopBookWriter& out)
{
	using namespace CoopRoutesDetail;
	out.u16(value.mostPerSector);
	const std::size_t towns = (std::min)(value.towns.size(), MaximumCoopMilitiaTowns);
	out.u16(static_cast<std::uint16_t>(towns));
	for (std::size_t i = 0; i < towns; ++i)
	{
		const CoopTownMilitia& town = value.towns[i];
		out.u8(town.town);
		out.u8(town.base);
		out.flag(town.fighting);
		const std::size_t sectors = (std::min)(town.sectors.size(), MaximumCoopTownSectors);
		out.u16(static_cast<std::uint16_t>(sectors));
		for (std::size_t j = 0; j < sectors; ++j)
		{
			const CoopTownMilitiaSector& sector = town.sectors[j];
			Sector(out, sector.sector);
			out.flag(sector.training); out.flag(sector.peaceful); out.flag(sector.controlled);
			out.u8(sector.onTheMove);
			for (const std::uint8_t count : sector.count) out.u8(count);
		}
	}
	const std::size_t sites = (std::min)(value.samSites.size(), std::size_t(16));
	out.u16(static_cast<std::uint16_t>(sites));
	for (std::size_t i = 0; i < sites; ++i) Sector(out, value.samSites[i]);
}

inline bool ReadCoopTownsMilitia(const std::vector<std::uint8_t>& bytes, CoopTownsMilitia& output)
{
	using namespace CoopRoutesDetail;
	CoopBookReader in(bytes);
	CoopTownsMilitia value;
	value.mostPerSector = in.u16();
	const std::size_t towns = in.count(5);
	if (towns > MaximumCoopMilitiaTowns) return false;
	std::array<bool, 256> seen{};
	for (std::size_t i = 0; i < towns && in.ok(); ++i)
	{
		CoopTownMilitia town;
		town.town = in.u8();
		town.base = in.u8();
		town.fighting = in.flag();
		const std::size_t sectors = in.count(8);
		if (!town.town || sectors > MaximumCoopTownSectors) return false;
		for (std::size_t j = 0; j < sectors; ++j)
		{
			CoopTownMilitiaSector sector;
			sector.sector = Sector(in);
			sector.training = in.flag(); sector.peaceful = in.flag(); sector.controlled = in.flag();
			sector.onTheMove = in.u8();
			for (std::uint8_t& count : sector.count) count = in.u8();
			// A sector belongs to one town.
			if (seen[sector.sector.packed()]) return false;
			seen[sector.sector.packed()] = true;
			town.sectors.push_back(sector);
		}
		value.towns.push_back(std::move(town));
	}
	const std::size_t sites = in.count(1);
	if (sites > 16) return false;
	for (std::size_t i = 0; i < sites; ++i) value.samSites.push_back(Sector(in));
	if (!in.done()) return false;
	output = std::move(value);
	return true;
}

inline void WriteCoopRouteOrder(const CoopRouteOrder& value, CoopBookWriter& out)
{
	using namespace CoopRoutesDetail;
	out.u16(static_cast<std::uint16_t>(value.groups.size()));
	for (const StrategicGroupId group : value.groups) Group(out, group);
	Sector(out, value.from);
	out.flag(value.onTheRoad);
	out.u16(static_cast<std::uint16_t>(value.stops.size()));
	for (const CoopRouteSector stop : value.stops) Sector(out, stop);
}

inline bool ReadCoopRouteOrder(const std::vector<std::uint8_t>& bytes, CoopRouteOrder& output)
{
	using namespace CoopRoutesDetail;
	CoopBookReader in(bytes);
	CoopRouteOrder value;
	const std::size_t groups = in.count(5);
	if (!groups || groups > MaximumCoopRouteOrderSquads) return false;
	for (std::size_t i = 0; i < groups; ++i)
	{
		const StrategicGroupId group = Group(in);
		if (!group.valid() || std::find(value.groups.begin(), value.groups.end(), group) != value.groups.end()) return false;
		value.groups.push_back(group);
	}
	value.from = Sector(in);
	value.onTheRoad = in.flag();
	const std::size_t stops = in.count(1);
	if (stops >= MaximumCoopRouteSectors) return false;
	for (std::size_t i = 0; i < stops; ++i) value.stops.push_back(Sector(in));
	if (!in.done()) return false;
	output = std::move(value);
	return true;
}

inline void WriteCoopSquadSplitOrder(const CoopSquadSplitOrder& value, CoopBookWriter& out)
{
	using namespace CoopRoutesDetail;
	Sector(out, value.sector);
	out.u16(static_cast<std::uint16_t>(value.squads.size()));
	for (const std::uint8_t squad : value.squads) out.u8(squad);
	out.u16(static_cast<std::uint16_t>(value.vehicles.size()));
	for (const std::uint8_t vehicle : value.vehicles) out.u8(vehicle);
	out.u16(static_cast<std::uint16_t>(value.going.size()));
	for (const TacticalEntityId actor : value.going) Actor(out, actor);
}

inline bool ReadCoopSquadSplitOrder(const std::vector<std::uint8_t>& bytes, CoopSquadSplitOrder& output)
{
	using namespace CoopRoutesDetail;
	CoopBookReader in(bytes);
	CoopSquadSplitOrder value;
	value.sector = Sector(in);
	const std::size_t squads = in.count(1);
	if (squads > MaximumCoopRouteOrderSquads) return false;
	for (std::size_t i = 0; i < squads; ++i) value.squads.push_back(in.u8());
	const std::size_t vehicles = in.count(1);
	if (vehicles > MaximumCoopSplitVehicles) return false;
	for (std::size_t i = 0; i < vehicles; ++i) value.vehicles.push_back(in.u8());
	const std::size_t going = in.count(6);
	if (!going || going > MaximumCoopSplitMercs) return false;
	for (std::size_t i = 0; i < going; ++i)
	{
		const TacticalEntityId actor = Actor(in);
		if (!actor.valid() || std::find(value.going.begin(), value.going.end(), actor) != value.going.end()) return false;
		value.going.push_back(actor);
	}
	if (!in.done()) return false;
	output = std::move(value);
	return true;
}

inline void WriteCoopTownMilitiaOrder(const CoopTownMilitiaOrder& value, CoopBookWriter& out)
{
	using namespace CoopRoutesDetail;
	out.u8(value.town);
	out.flag(value.disband);
	out.u16(static_cast<std::uint16_t>(value.rows.size()));
	for (const CoopTownMilitiaOrder::Row& row : value.rows)
	{
		Sector(out, row.sector);
		for (const std::uint8_t count : row.before) out.u8(count);
		for (const std::uint8_t count : row.count) out.u8(count);
	}
}

inline bool ReadCoopTownMilitiaOrder(const std::vector<std::uint8_t>& bytes, CoopTownMilitiaOrder& output)
{
	using namespace CoopRoutesDetail;
	CoopBookReader in(bytes);
	CoopTownMilitiaOrder value;
	value.town = in.u8();
	value.disband = in.flag();
	const std::size_t rows = in.count(7);
	if (!value.town || !rows || rows > MaximumCoopTownSectors) return false;
	std::array<bool, 256> seen{};
	for (std::size_t i = 0; i < rows; ++i)
	{
		CoopTownMilitiaOrder::Row row;
		row.sector = Sector(in);
		for (std::uint8_t& count : row.before) count = in.u8();
		for (std::uint8_t& count : row.count) count = in.u8();
		if (seen[row.sector.packed()]) return false;
		seen[row.sector.packed()] = true;
		value.rows.push_back(row);
	}
	if (!in.done()) return false;
	output = std::move(value);
	return true;
}

// Stock has no words for these: in single player every merc is the player's.
inline constexpr const wchar_t* CoopRouteOthersSquad = L"That squad belongs to the other player.";
inline constexpr const wchar_t* CoopRouteOthersMerc = L"Mercs of the other player stay with their squad.";
// The detail of an applied route.
inline constexpr std::uint32_t CoopRouteSet = 1, CoopRouteEnded = 2;
// What an answer's detail says about a refused route or split: stock's sentence, and
// which merc it is about (their place in the order's or the page's list, below 4096).
constexpr std::uint32_t CoopRouteRefusal(std::int8_t reason, std::uint16_t slot) noexcept
{
	return reason < 0 ? 0u : 1u + static_cast<std::uint32_t>(reason) + (static_cast<std::uint32_t>(slot) << 8);
}
struct CoopRouteRefusalSaid { std::uint8_t sentence = 0; std::uint16_t slot = 0; };
constexpr bool ReadCoopRouteRefusal(std::uint32_t detail, CoopRouteRefusalSaid& said) noexcept
{
	if (!(detail & 0xFFu) || (detail & 0xFFu) > MaximumCoopRouteReason + 1u || detail >> 24) return false;
	said = {static_cast<std::uint8_t>((detail & 0xFFu) - 1u), static_cast<std::uint16_t>(detail >> 8)};
	return true;
}
}

#endif
