#ifndef MULTIPLAYER_COOP_VEHICLES_H
#define MULTIPLAYER_COOP_VEHICLES_H

#include "CoopBook.h"
#include "CoopCampaignGroups.h"

#include <Engine/Adapters/JA2/StrategicGroup.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The team's vehicles and Skyrider's helicopter: the chapter Vehicles of the shared
// book (CoopBook.h).
//
// Page 0 is what every player may know, the same for all: each vehicle with who sits
// where and how it is, the helicopter's flight, fuel, prices, refuelling places and the
// airspace it pays for, and the question somebody still has to answer (stock's box about
// the passengers, or Waldo's offer). Page 1 are the lines Skyrider, Waldo and the mines'
// foremen spoke a moment ago: a client plays each once.
//
// Orders of a player on the map: get into a vehicle, send Skyrider along a way the
// player clicked together sector by sector, and answer the question. Leaving a vehicle on
// the map is stock's squad box, and everything in a loaded sector is a tactical order.
namespace CoopSession
{
inline constexpr std::size_t CoopVehicleSeats = 10;             // stock's MAXPASSENGERS
inline constexpr std::size_t MaximumCoopVehicles = 64;
inline constexpr std::size_t MaximumCoopHelicopterWay = 200;    // sectors, the first included
inline constexpr std::size_t MaximumCoopRefuelSites = 30;       // stock's MAX_NUMBER_OF_REFUEL_SITES
inline constexpr std::size_t MaximumCoopPointedSectors = 4;
inline constexpr std::size_t MaximumCoopVehicleSayings = 8;
inline constexpr std::size_t MaximumCoopSayingName = 32, MaximumCoopSayingText = 240;

inline constexpr std::uint16_t CoopVehicleBoardOrder = CoopBookOrderKind(CoopBookChapter::Vehicles, 0);
inline constexpr std::uint16_t CoopHelicopterFlyOrder = CoopBookOrderKind(CoopBookChapter::Vehicles, 1);
inline constexpr std::uint16_t CoopVehicleAnswerOrder = CoopBookOrderKind(CoopBookChapter::Vehicles, 2);

struct CoopVehicleSector
{
	std::uint8_t x = 0, y = 0;
	bool valid() const noexcept { return ValidCoopCampaignSector(x, y); }
	friend bool operator==(CoopVehicleSector a, CoopVehicleSector b) noexcept { return a.x == b.x && a.y == b.y; }
	friend bool operator!=(CoopVehicleSector a, CoopVehicleSector b) noexcept { return !(a == b); }
};
// One step north, east, south or west.
constexpr bool CoopVehicleNeighbours(CoopVehicleSector a, CoopVehicleSector b) noexcept
{
	return (a.x == b.x && (a.y + 1 == b.y || b.y + 1 == a.y)) || (a.y == b.y && (a.x + 1 == b.x || b.x + 1 == a.x));
}

struct CoopVehicle
{
	std::uint8_t id = 0;            // stock's number of it (pVehicleList)
	std::uint8_t type = 0;          // stock's kind; the client has the names and seats
	std::uint8_t x = 0, y = 0, z = 0;
	bool between = false;           // on the road
	bool usable = false;            // stock lets the team use it (OKUseVehicle)
	bool destroyed = false;
	TacticalEntityId body{};        // its own person in a loaded sector; none for the helicopter
	StrategicGroupId group{};
	std::uint8_t fuel = 0;          // percent
	std::uint8_t health = 0, mostHealth = 0;
	std::uint8_t seats = 0;
	std::uint8_t driver = NoSeat;   // the driver's seat, when somebody drives
	std::array<TacticalEntityId, CoopVehicleSeats> riders{};   // by seat; an empty seat is not valid
	static constexpr std::uint8_t NoSeat = 0xFF;

	std::size_t aboard() const noexcept
	{
		return static_cast<std::size_t>(std::count_if(riders.begin(), riders.end(),
			[](const TacticalEntityId& rider) { return rider.valid(); }));
	}
	// The seat somebody sits in, or NoSeat.
	std::uint8_t seatOf(const TacticalEntityId& merc) const noexcept
	{
		for (std::size_t seat = 0; merc.valid() && seat < riders.size(); ++seat)
			if (riders[seat] == merc) return static_cast<std::uint8_t>(seat);
		return NoSeat;
	}
};

// Why an order about a vehicle was refused; the client says it as stock would.
enum class CoopVehicleRefusal : std::uint8_t
{
	None, MercUnavailable, OutOfReach, Full, NeverManned, EnemiesBelow, Grounded, TooFar, NoWay
};

// Why Skyrider takes no orders, in the order stock explains it (ExplainWhySkyriderCantFly).
enum class CoopHelicopterGrounded : std::uint8_t
{
	No, OwedMoney, ReturningToBase, EnemiesInSector, DrassenDisloyal, UnderRepair, TooDamaged, OutOfFuel, Unavailable,
	Last = Unavailable
};

struct CoopHelicopter
{
	bool owned = false;             // the team has it; the rest means nothing otherwise
	std::uint8_t vehicle = 0;       // its number among the vehicles
	std::uint8_t x = 0, y = 0;
	CoopVehicleSector next{};       // where it is going right now, while between two sectors
	bool overNext = false;          // more than half way: its picture is over the next sector
	bool airborne = false, hovering = false;
	CoopHelicopterGrounded grounded = CoopHelicopterGrounded::Unavailable;
	std::uint8_t mercsBelow = 0;    // in its sector, for stock's hint about an empty helicopter
	std::uint8_t hits = 0, repairHours = 0;
	std::uint16_t range = 0;        // sectors a full tank lasts
	std::uint16_t flown = 0;        // since the last refuelling
	std::uint8_t sectorMinutes = 0; // one sector takes this long
	bool slowRefuel = false;        // stock's alternative fuel system: its box has more lines
	std::uint32_t safeCost = 0, unsafeCost = 0;    // for one sector
	std::uint32_t bill = 0;         // flown and not paid yet
	std::uint32_t owed = 0;         // what the team could not pay
	std::vector<CoopVehicleSector> way;            // where it is told to go, its own sector first
	struct RefuelSite { CoopVehicleSector sector{}; bool available = false; };
	std::vector<RefuelSite> refuel;
	std::vector<CoopVehicleSector> pointed;        // sectors he is talking about (stock's red locator)
	std::array<std::uint8_t, 32> enemyAir{};       // a bit for every sector the enemy's SAM sites watch
	// Skyrider himself, for what he answers to the player who plots for him.
	std::uint16_t pilotVoice = 0, pilotFace = 0;   // the numbers of his sounds and his picture
	std::wstring pilotName;

	static constexpr std::size_t bit(CoopVehicleSector sector) noexcept
	{
		return static_cast<std::size_t>(sector.y - 1) * 16u + (sector.x - 1u);
	}
	bool unsafe(CoopVehicleSector sector) const noexcept
	{
		return sector.valid() && (enemyAir[bit(sector) / 8] >> (bit(sector) % 8) & 1u);
	}
	void setUnsafe(CoopVehicleSector sector) noexcept
	{
		if (sector.valid()) enemyAir[bit(sector) / 8] = static_cast<std::uint8_t>(enemyAir[bit(sector) / 8] | 1u << (bit(sector) % 8));
	}
	// What a way costs; the sector it starts in is not paid for.
	std::uint32_t price(const std::vector<CoopVehicleSector>& route) const noexcept
	{
		std::uint32_t total = 0;
		for (std::size_t step = 1; step < route.size(); ++step) total += unsafe(route[step]) ? unsafeCost : safeCost;
		return total;
	}
};

enum class CoopVehicleQuestionKind : std::uint8_t { None, KickOutPassengers, WaldoRepair, Last = WaldoRepair };
struct CoopVehicleQuestion
{
	std::uint32_t number = 0;       // rising; 0: nobody is asked anything
	CoopVehicleQuestionKind kind = CoopVehicleQuestionKind::None;
	std::uint32_t price = 0;        // Waldo's
	std::uint8_t hours = 0;
	std::wstring who;               // and his name
};

struct CoopVehiclesPage
{
	std::vector<CoopVehicle> vehicles;
	CoopHelicopter helicopter;
	CoopVehicleQuestion question;

	const CoopVehicle* find(std::uint8_t id) const noexcept
	{
		const auto found = std::find_if(vehicles.begin(), vehicles.end(), [id](const CoopVehicle& one) { return one.id == id; });
		return found == vehicles.end() ? nullptr : &*found;
	}
	// The vehicle somebody sits in, or the one that is this actor itself.
	const CoopVehicle* carrying(const TacticalEntityId& merc) const noexcept
	{
		const auto found = std::find_if(vehicles.begin(), vehicles.end(), [&](const CoopVehicle& one) {
			return merc.valid() && (one.body == merc || one.seatOf(merc) != CoopVehicle::NoSeat); });
		return found == vehicles.end() ? nullptr : &*found;
	}
};

namespace CoopVehicleWire
{
inline constexpr std::uint8_t Version = 1;
inline void Put(CoopBookWriter& out, const TacticalEntityId& id) { out.u16(id.slot); out.u32(id.incarnation); }
inline TacticalEntityId Entity(CoopBookReader& in) noexcept
{
	TacticalEntityId id;
	id.slot = in.u16();
	id.incarnation = in.u32();
	return id;
}
inline void Put(CoopBookWriter& out, CoopVehicleSector sector) { out.u8(sector.x); out.u8(sector.y); }
inline CoopVehicleSector Sector(CoopBookReader& in) noexcept
{
	CoopVehicleSector sector;
	sector.x = in.u8();
	sector.y = in.u8();
	return sector;
}
inline void Put(CoopBookWriter& out, const std::vector<CoopVehicleSector>& sectors)
{
	out.u16(static_cast<std::uint16_t>(sectors.size()));
	for (const CoopVehicleSector sector : sectors) Put(out, sector);
}
// Sectors on the map, no more than this many.
inline bool Sectors(CoopBookReader& in, std::size_t most, std::vector<CoopVehicleSector>& sectors)
{
	const std::size_t count = in.count(2);
	if (!in.ok() || count > most) return false;
	sectors.clear();
	for (std::size_t i = 0; i < count; ++i)
	{
		sectors.push_back(Sector(in));
		if (!sectors.back().valid()) return false;
	}
	return true;
}
}

// Step by step from one sector to the next.
inline bool ValidCoopHelicopterWay(const std::vector<CoopVehicleSector>& way) noexcept
{
	if (way.empty() || way.size() > MaximumCoopHelicopterWay) return false;
	for (std::size_t step = 0; step < way.size(); ++step)
		if (!way[step].valid() || (step && !CoopVehicleNeighbours(way[step - 1], way[step]))) return false;
	return true;
}

inline bool ValidCoopVehicle(const CoopVehicle& one) noexcept
{
	if (!ValidCoopCampaignSector(one.x, one.y) || one.z > 3 || one.fuel > 100 || one.seats > CoopVehicleSeats ||
		one.health > one.mostHealth || (one.driver != CoopVehicle::NoSeat &&
			(one.driver >= one.seats || !one.riders[one.driver].valid()))) return false;
	for (std::size_t seat = 0; seat < one.riders.size(); ++seat)
	{
		if (!one.riders[seat].valid()) continue;
		if (seat >= one.seats || one.riders[seat] == one.body) return false;
		// Nobody sits in two seats.
		for (std::size_t other = 0; other < seat; ++other)
			if (one.riders[other] == one.riders[seat]) return false;
	}
	return true;
}

inline bool ValidCoopVehiclesPage(const CoopVehiclesPage& page) noexcept
{
	if (page.vehicles.size() > MaximumCoopVehicles) return false;
	for (std::size_t i = 0; i < page.vehicles.size(); ++i)
		if (!ValidCoopVehicle(page.vehicles[i]) || (i && page.vehicles[i - 1].id >= page.vehicles[i].id)) return false;
	const CoopHelicopter& heli = page.helicopter;
	if (heli.owned && (!ValidCoopCampaignSector(heli.x, heli.y) || !heli.sectorMinutes ||
		heli.grounded > CoopHelicopterGrounded::Last || heli.refuel.size() > MaximumCoopRefuelSites ||
		heli.pointed.size() > MaximumCoopPointedSectors || (heli.next != CoopVehicleSector{} && !heli.next.valid()) ||
		(heli.overNext && !heli.next.valid()) || (!heli.way.empty() && !ValidCoopHelicopterWay(heli.way)))) return false;
	for (const auto& site : heli.refuel) if (!site.sector.valid()) return false;
	for (const CoopVehicleSector sector : heli.pointed) if (!sector.valid()) return false;
	return page.question.kind <= CoopVehicleQuestionKind::Last &&
		(page.question.number != 0) == (page.question.kind != CoopVehicleQuestionKind::None);
}

inline bool WriteCoopVehiclesPage(const CoopVehiclesPage& page, CoopBookWriter& out)
{
	if (!ValidCoopVehiclesPage(page)) return false;
	using namespace CoopVehicleWire;
	out.u8(Version);
	out.u16(static_cast<std::uint16_t>(page.vehicles.size()));
	for (const CoopVehicle& one : page.vehicles)
	{
		out.u8(one.id); out.u8(one.type); out.u8(one.x); out.u8(one.y); out.u8(one.z);
		out.flag(one.between); out.flag(one.usable); out.flag(one.destroyed);
		Put(out, one.body);
		out.u8(one.group.slot); out.u32(one.group.incarnation);
		out.u8(one.fuel); out.u8(one.health); out.u8(one.mostHealth); out.u8(one.seats); out.u8(one.driver);
		for (std::size_t seat = 0; seat < one.seats; ++seat) Put(out, one.riders[seat]);
	}
	const CoopHelicopter& heli = page.helicopter;
	out.flag(heli.owned);
	if (heli.owned)
	{
		out.u8(heli.vehicle); out.u8(heli.x); out.u8(heli.y); Put(out, heli.next); out.flag(heli.overNext);
		out.flag(heli.airborne); out.flag(heli.hovering); out.u8(static_cast<std::uint8_t>(heli.grounded));
		out.u8(heli.mercsBelow); out.u8(heli.hits); out.u8(heli.repairHours); out.u16(heli.range); out.u16(heli.flown);
		out.u8(heli.sectorMinutes); out.flag(heli.slowRefuel);
		out.u32(heli.safeCost); out.u32(heli.unsafeCost); out.u32(heli.bill); out.u32(heli.owed);
		Put(out, heli.way);
		out.u16(static_cast<std::uint16_t>(heli.refuel.size()));
		for (const auto& site : heli.refuel) { Put(out, site.sector); out.flag(site.available); }
		Put(out, heli.pointed);
		out.raw(heli.enemyAir.data(), heli.enemyAir.size());
		out.u16(heli.pilotVoice); out.u16(heli.pilotFace); out.text(heli.pilotName.c_str(), MaximumCoopSayingName);
	}
	out.u32(page.question.number); out.u8(static_cast<std::uint8_t>(page.question.kind));
	out.u32(page.question.price); out.u8(page.question.hours); out.text(page.question.who.c_str(), MaximumCoopSayingName);
	return true;
}

inline bool ReadCoopVehiclesPage(const std::vector<std::uint8_t>& bytes, CoopVehiclesPage& output)
{
	using namespace CoopVehicleWire;
	CoopBookReader in(bytes);
	if (in.u8() != Version) return false;
	CoopVehiclesPage page;
	const std::size_t vehicles = in.count(24);
	if (!in.ok() || vehicles > MaximumCoopVehicles) return false;
	for (std::size_t i = 0; i < vehicles; ++i)
	{
		CoopVehicle one;
		one.id = in.u8(); one.type = in.u8(); one.x = in.u8(); one.y = in.u8(); one.z = in.u8();
		one.between = in.flag(); one.usable = in.flag(); one.destroyed = in.flag();
		one.body = Entity(in);
		one.group.slot = in.u8(); one.group.incarnation = in.u32();
		one.fuel = in.u8(); one.health = in.u8(); one.mostHealth = in.u8(); one.seats = in.u8(); one.driver = in.u8();
		if (!in.ok() || one.seats > CoopVehicleSeats) return false;
		for (std::size_t seat = 0; seat < one.seats; ++seat) one.riders[seat] = Entity(in);
		page.vehicles.push_back(one);
	}
	CoopHelicopter& heli = page.helicopter;
	heli.owned = in.flag();
	if (heli.owned)
	{
		heli.vehicle = in.u8(); heli.x = in.u8(); heli.y = in.u8(); heli.next = Sector(in); heli.overNext = in.flag();
		heli.airborne = in.flag(); heli.hovering = in.flag(); heli.grounded = static_cast<CoopHelicopterGrounded>(in.u8());
		heli.mercsBelow = in.u8(); heli.hits = in.u8(); heli.repairHours = in.u8(); heli.range = in.u16(); heli.flown = in.u16();
		heli.sectorMinutes = in.u8(); heli.slowRefuel = in.flag();
		heli.safeCost = in.u32(); heli.unsafeCost = in.u32(); heli.bill = in.u32(); heli.owed = in.u32();
		if (!Sectors(in, MaximumCoopHelicopterWay, heli.way)) return false;
		const std::size_t sites = in.count(3);
		if (!in.ok() || sites > MaximumCoopRefuelSites) return false;
		for (std::size_t i = 0; i < sites; ++i)
		{
			CoopHelicopter::RefuelSite site;
			site.sector = Sector(in);
			site.available = in.flag();
			heli.refuel.push_back(site);
		}
		if (!Sectors(in, MaximumCoopPointedSectors, heli.pointed)) return false;
		(void)in.raw(heli.enemyAir.data(), heli.enemyAir.size());
		heli.pilotVoice = in.u16(); heli.pilotFace = in.u16(); heli.pilotName = in.text(MaximumCoopSayingName);
	}
	page.question.number = in.u32(); page.question.kind = static_cast<CoopVehicleQuestionKind>(in.u8());
	page.question.price = in.u32(); page.question.hours = in.u8(); page.question.who = in.text(MaximumCoopSayingName);
	if (!in.done() || !ValidCoopVehiclesPage(page)) return false;
	output = std::move(page);
	return true;
}

// A line somebody outside the team spoke on the map: Skyrider, Waldo, a foreman. The
// numbers rise, so a client that was away does not play an old one again.
struct CoopVehicleSaying
{
	std::uint32_t number = 0;
	std::uint16_t profile = 0, quote = 0;
	std::uint16_t voice = 0, face = 0;   // the numbers of the sound and the picture
	std::uint16_t x = 320, y = 40;       // where stock puts the panel, on its 640 by 480 map
	std::wstring name, text;
};
inline bool ValidCoopVehicleSayings(const std::vector<CoopVehicleSaying>& sayings) noexcept
{
	if (sayings.size() > MaximumCoopVehicleSayings) return false;
	for (std::size_t i = 0; i < sayings.size(); ++i)
		if (!sayings[i].number || (i && sayings[i - 1].number >= sayings[i].number) || sayings[i].x > 640 || sayings[i].y > 480) return false;
	return true;
}
inline bool WriteCoopVehicleSayings(const std::vector<CoopVehicleSaying>& sayings, CoopBookWriter& out)
{
	if (!ValidCoopVehicleSayings(sayings)) return false;
	out.u16(static_cast<std::uint16_t>(sayings.size()));
	for (const CoopVehicleSaying& one : sayings)
	{
		out.u32(one.number); out.u16(one.profile); out.u16(one.quote); out.u16(one.voice); out.u16(one.face);
		out.u16(one.x); out.u16(one.y);
		out.text(one.name.c_str(), MaximumCoopSayingName); out.text(one.text.c_str(), MaximumCoopSayingText);
	}
	return true;
}
inline bool ReadCoopVehicleSayings(const std::vector<std::uint8_t>& bytes, std::vector<CoopVehicleSaying>& output)
{
	CoopBookReader in(bytes);
	std::vector<CoopVehicleSaying> sayings;
	for (std::size_t left = in.count(20); left; --left)
	{
		CoopVehicleSaying one;
		one.number = in.u32(); one.profile = in.u16(); one.quote = in.u16(); one.voice = in.u16(); one.face = in.u16();
		one.x = in.u16(); one.y = in.u16();
		one.name = in.text(MaximumCoopSayingName); one.text = in.text(MaximumCoopSayingText);
		sayings.push_back(one);
	}
	if (!in.done() || !ValidCoopVehicleSayings(sayings)) return false;
	output = std::move(sayings);
	return true;
}

struct CoopVehicleBoarding
{
	TacticalEntityId merc{};
	std::uint8_t vehicle = 0;
};
inline bool WriteCoopVehicleBoarding(const CoopVehicleBoarding& order, CoopBookWriter& out)
{
	if (!order.merc.valid()) return false;
	CoopVehicleWire::Put(out, order.merc);
	out.u8(order.vehicle);
	return true;
}
inline bool ReadCoopVehicleBoarding(const std::vector<std::uint8_t>& bytes, CoopVehicleBoarding& output)
{
	CoopBookReader in(bytes);
	CoopVehicleBoarding order;
	order.merc = CoopVehicleWire::Entity(in);
	order.vehicle = in.u8();
	if (!in.done() || !order.merc.valid()) return false;
	output = order;
	return true;
}

// The whole way, from the sector the player saw the helicopter in; that sector alone
// takes back the way it had.
inline bool WriteCoopHelicopterFlight(const std::vector<CoopVehicleSector>& way, CoopBookWriter& out)
{
	if (!ValidCoopHelicopterWay(way)) return false;
	CoopVehicleWire::Put(out, way);
	return true;
}
inline bool ReadCoopHelicopterFlight(const std::vector<std::uint8_t>& bytes, std::vector<CoopVehicleSector>& output)
{
	CoopBookReader in(bytes);
	std::vector<CoopVehicleSector> way;
	if (!CoopVehicleWire::Sectors(in, MaximumCoopHelicopterWay, way) || !in.done() || !ValidCoopHelicopterWay(way)) return false;
	output = std::move(way);
	return true;
}

inline bool WriteCoopVehicleAnswer(std::uint32_t question, bool yes, CoopBookWriter& out)
{
	if (!question) return false;
	out.u32(question);
	out.flag(yes);
	return true;
}
inline bool ReadCoopVehicleAnswer(const std::vector<std::uint8_t>& bytes, std::uint32_t& question, bool& yes)
{
	CoopBookReader in(bytes);
	const std::uint32_t number = in.u32();
	const bool agreed = in.flag();
	if (!in.done() || !number) return false;
	question = number;
	yes = agreed;
	return true;
}
}

#endif
