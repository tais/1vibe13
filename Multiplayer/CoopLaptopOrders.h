#ifndef MULTIPLAYER_COOP_LAPTOP_ORDERS_H
#define MULTIPLAYER_COOP_LAPTOP_ORDERS_H

#include "CoopBook.h"

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// What a player may order on stock's own laptop, where stock would change the campaign
// itself (Laptop/LaptopGate.h). Orders of the shared book's chapter Laptop. An answer
// "Refused" says in its detail which rule it was, so the page can use stock's own words.
namespace CoopSession
{
enum class CoopLaptopOrder : std::uint8_t
{
	Mail = 0, HireAim = 1, AimTalk = 2, Seen = 3, OpenMercAccount = 4, PayMercs = 5,
	HireMerc = 6, HireImp = 7, Insure = 8, BuyFromBobbyRay = 9, SendFlowers = 10,
	ReadFile = 11, HirePmcTeam = 12, BuyIntel = 13, HandInPhoto = 14,
	// A chapter has sixteen kinds of orders: from here on they are of LaptopOrders2.
	SubscribeWho = 16, SwitchFactories = 17, DismissMilitia = 18
};
constexpr std::uint16_t CoopLaptopOrderKind(CoopLaptopOrder order) noexcept
{
	const unsigned number = static_cast<unsigned>(order);
	return number < 16 ? CoopBookOrderKind(CoopBookChapter::Laptop, number) :
		CoopBookOrderKind(CoopBookChapter::LaptopOrders2, number - 16);
}
enum class CoopLaptopRefusal : std::uint32_t { Other = 0, NoMoney = 1, TeamFull = 2 };

// One list of fields for both directions: `fields(f)` of an order names them in turn.
class CoopOrderOut
{
public:
	explicit CoopOrderOut(CoopBookWriter& to) : to_(to) {}
	void operator()(const bool& value) { to_.flag(value); }
	void operator()(const std::uint8_t& value) { to_.u8(value); }
	void operator()(const std::int8_t& value) { to_.i8(value); }
	void operator()(const std::uint16_t& value) { to_.u16(value); }
	void operator()(const std::uint32_t& value) { to_.u32(value); }
	void operator()(const std::int32_t& value) { to_.i32(value); }
	void text(const std::wstring& value, std::size_t maximum) { to_.text(value.c_str(), maximum); }
	void text(const std::string& value, std::size_t maximum)
	{
		const std::size_t size = value.size() < maximum ? value.size() : maximum;
		to_.u8(static_cast<std::uint8_t>(size));
		for (std::size_t i = 0; i < size; ++i) to_.u8(static_cast<std::uint8_t>(value[i]));
	}
	template <class T, std::size_t Size>
	void operator()(const std::array<T, Size>& values) { for (const T& value : values) (*this)(value); }
	template <class Row, class Each>
	void rows(const std::vector<Row>& values, std::size_t, std::size_t, Each&& each)
	{
		to_.u16(static_cast<std::uint16_t>(values.size()));
		for (const Row& value : values) each(*this, value);
	}

private:
	CoopBookWriter& to_;
};

class CoopOrderIn
{
public:
	explicit CoopOrderIn(CoopBookReader& from) : from_(from) {}
	void operator()(bool& value) { value = from_.flag(); }
	void operator()(std::uint8_t& value) { value = from_.u8(); }
	void operator()(std::int8_t& value) { value = from_.i8(); }
	void operator()(std::uint16_t& value) { value = from_.u16(); }
	void operator()(std::uint32_t& value) { value = from_.u32(); }
	void operator()(std::int32_t& value) { value = from_.i32(); }
	void text(std::wstring& value, std::size_t maximum) { value = from_.text(maximum); }
	void text(std::string& value, std::size_t maximum)
	{
		std::vector<std::uint8_t> letters(from_.u8());
		if (letters.size() > maximum) { fits_ = false; letters.clear(); }
		if (!letters.empty() && !from_.raw(letters.data(), letters.size())) letters.clear();
		value.assign(letters.begin(), letters.end());
	}
	template <class T, std::size_t Size>
	void operator()(std::array<T, Size>& values) { for (T& value : values) (*this)(value); }
	template <class Row, class Each>
	void rows(std::vector<Row>& values, std::size_t rowBytes, std::size_t maximum, Each&& each)
	{
		const std::size_t count = from_.count(rowBytes);
		if (count > maximum) { fits_ = false; values.clear(); return; }
		values.assign(count, Row{});
		for (Row& value : values) each(*this, value);
	}
	bool done() const noexcept { return fits_ && from_.done(); }

private:
	CoopBookReader& from_;
	bool fits_ = true;
};

// A mail was read, or thrown away. The date tells it from a later one with its number.
struct CoopMailOrder
{
	bool remove = false;
	std::int32_t id = 0;
	std::uint32_t date = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f) { f(self.remove); f(self.id); f(self.date); }
};
// A file of the laptop's file viewer was read: which one, and when it came.
struct CoopFileOrder
{
	std::uint8_t code = 0;
	std::uint32_t date = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f) { f(self.code); f(self.date); }
};
// `price` is the most the player agreed to pay, everywhere below.
struct CoopAimHireOrder
{
	std::uint8_t profile = 0, days = 0;
	bool gear = false;
	std::int8_t kit = -1;
	std::int32_t price = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f(self.profile); f(self.days); f(self.gear); f(self.kit); f(self.price);
	}
};
// A message on the answering machine, or a merc who waited too long and hung up.
struct CoopAimTalkOrder
{
	bool annoyed = false;
	std::uint8_t profile = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f) { f(self.annoyed); f(self.profile); }
};
struct CoopMercHireOrder
{
	std::uint8_t profile = 0;
	bool gear = false;
	std::uint8_t kit = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f(self.profile); f(self.gear); f(self.kit);
	}
};
struct CoopInsuranceOrder
{
	std::uint8_t profile = 0;
	std::int32_t days = 0, price = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f(self.profile); f(self.days); f(self.price);
	}
};
struct CoopBobbyRayOrder
{
	// `place` = where it stands in the shop's list, which may have changed meanwhile.
	struct Item { std::uint16_t item = 0, place = 0; std::uint8_t count = 0; bool used = false; };
	std::uint16_t destination = 0;
	std::uint8_t service = 0;
	std::int32_t price = 0;
	std::vector<Item> items;
	static constexpr std::size_t MaximumItems = 100;
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f(self.destination); f(self.service); f(self.price);
		f.rows(self.items, 6, MaximumItems, [](auto& row, auto& item) {
			row(item.item); row(item.place); row(item.count); row(item.used);
		});
	}
};
// People of the private military company, to a sector they can be landed in.
struct CoopPmcOrder
{
	std::uint8_t regulars = 0, veterans = 0, sector = 0;
	std::int32_t price = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f(self.regulars); f(self.veterans); f(self.sector); f(self.price);
	}
};
// The intel market sells looks at a part of the map (`number` = which of the sixteen), and
// the lines of its list, which also say what they are: their numbers shift.
struct CoopIntelOrder
{
	enum : std::uint8_t { Scan = 0, AdvancedScan = 1, Line = 2 };
	std::uint8_t what = Scan;
	std::uint8_t number = 0, text = 0;
	std::int32_t price = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f(self.what); f(self.number); f(self.text); f(self.price);
	}
};
struct CoopPhotoOrder
{
	std::uint8_t photo = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f) { f(self.photo); }
};
// The data of the World Health Organization, or no longer.
struct CoopWhoOrder
{
	bool subscribe = false;
	std::int32_t price = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f) { f(self.subscribe); f(self.price); }
};
// What a player switched on the page of the factories.
struct CoopFactoriesOrder
{
	struct Line { std::uint8_t sector = 0, facility = 0, line = 0; bool on = false; };
	std::vector<Line> lines;
	static constexpr std::size_t MaximumLines = 256;
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f.rows(self.lines, 4, MaximumLines, [](auto& row, auto& line) {
			row(line.sector); row(line.facility); row(line.line); row(line.on);
		});
	}
};
// One of the militia is let go, by the number of the roster.
struct CoopMilitiaDismissOrder
{
	std::uint32_t militia = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f) { f(self.militia); }
};
struct CoopFlowerOrder
{
	std::uint8_t bouquet = 0, extras = 0;
	bool nextDay = false;
	std::uint16_t destination = 0;
	std::int32_t price = 0;
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f(self.bouquet); f(self.extras); f(self.nextDay); f(self.destination); f(self.price);
	}
};

// What the pages said to a player and stock remembers for the next visit, so that nobody
// hears it twice. The server takes over what is new; the same twice changes nothing.
struct CoopLaptopSeenOrder
{
	enum : std::uint32_t
	{
		MercOpening = 1u << 0, NewMercs = 1u << 1, LostMercs = 1u << 2, ServerDown = 1u << 3,
		FirstDeath = 1u << 4, FloMarried = 1u << 5, Debt = 1u << 6, Larry = 1u << 7, BobbyRayClosed = 1u << 8,
		All = (1u << 9) - 1
	};
	std::uint32_t told = 0;
	// How far the owner of M.E.R.C. is with their introductions.
	std::uint8_t mercVisits = 0;
	// Bit = number of the bookmark (laptop.h).
	std::uint32_t bookmarks = 0, removedBookmarks = 0;
	// Dead mercs that M.E.R.C.'s owner spoke about.
	std::vector<std::uint8_t> mourned;
	static constexpr std::size_t MaximumMourned = 64;
	bool empty() const noexcept { return !told && !mercVisits && !bookmarks && !removedBookmarks && mourned.empty(); }
	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		f(self.told); f(self.mercVisits); f(self.bookmarks); f(self.removedBookmarks);
		f.rows(self.mourned, 1, MaximumMourned, [](auto& row, auto& profile) { row(profile); });
	}
};

template <class Order>
CoopBookWriter WriteCoopLaptopOrder(const Order& order)
{
	CoopBookWriter to;
	CoopOrderOut out(to);
	Order::fields(order, out);
	return to;
}
template <class Order>
bool ReadCoopLaptopOrder(const std::vector<std::uint8_t>& bytes, Order& order)
{
	CoopBookReader from(bytes);
	CoopOrderIn in(from);
	Order read;
	Order::fields(read, in);
	if (!in.done()) return false;
	order = std::move(read);
	return true;
}
}

#endif
