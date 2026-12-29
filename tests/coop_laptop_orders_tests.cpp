// What a player orders on stock's laptop, as bytes: out and in again, and nothing of
// another length or shape gets through.
#include "CoopLaptopOrders.h"

#include <cstdio>
#include <set>

using namespace CoopSession;
namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)
using Bytes = std::vector<std::uint8_t>;

// The bytes of an order are the order: they read as what they were written from, and
// neither fewer nor more of them are one.
template <class Order>
Bytes Trip(const Order& order, const char* name)
{
	const Bytes bytes = WriteCoopLaptopOrder(order).bytes();
	Order read;
	CHECK(bytes.size() <= MaximumCoopBookOrderBytes, name);
	CHECK(ReadCoopLaptopOrder(bytes, read) && WriteCoopLaptopOrder(read).bytes() == bytes, name);
	for (std::size_t size = 0; size < bytes.size(); ++size)
	{
		Order unchanged = order;
		CHECK(!ReadCoopLaptopOrder(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)), unchanged) &&
			WriteCoopLaptopOrder(unchanged).bytes() == bytes, name);
	}
	Bytes more = bytes;
	more.push_back(0);
	CHECK(!ReadCoopLaptopOrder(more, read), name);
	// Whatever a broken client sends either is no order or is one that writes the same bytes.
	std::uint32_t seed = 7;
	for (unsigned i = 0; i < 2000; ++i)
	{
		seed = seed * 1103515245u + 12345u;
		Bytes broken = bytes;
		broken[(seed >> 16) % broken.size()] = static_cast<std::uint8_t>(seed >> 8);
		Order other;
		if (ReadCoopLaptopOrder(broken, other)) CHECK(WriteCoopLaptopOrder(other).bytes() == broken, name);
	}
	return bytes;
}

void Orders()
{
	CoopMailOrder mail;
	mail.remove = true; mail.id = -3; mail.date = 0xFFFFFFF0u;
	CHECK(Trip(mail, "mail").size() == 9, "a mail order is its three fields");

	CoopAimHireOrder aim;
	aim.profile = 254; aim.days = 14; aim.gear = true; aim.kit = 4; aim.price = 123456;
	(void)Trip(aim, "an A.I.M. hire");
	CoopAimHireOrder readAim;
	CHECK(ReadCoopLaptopOrder(WriteCoopLaptopOrder(aim).bytes(), readAim) && readAim.profile == 254 && readAim.days == 14 &&
		readAim.gear && readAim.kit == 4 && readAim.price == 123456, "every field of a hire arrives");

	CoopFileOrder file;
	file.code = 100; file.date = 1440;
	CHECK(Trip(file, "a file").size() == 5, "a file is its number and its date");

	CoopAimTalkOrder talk;
	talk.annoyed = true; talk.profile = 12;
	(void)Trip(talk, "a word at A.I.M.");
	CoopMercHireOrder merc;
	merc.profile = 40; merc.gear = true; merc.kit = 2;
	(void)Trip(merc, "a M.E.R.C. hire");
	CoopInsuranceOrder insurance;
	insurance.profile = 9; insurance.days = 14; insurance.price = 900;
	(void)Trip(insurance, "an insurance");
	CoopFlowerOrder flowers;
	flowers.bouquet = 9; flowers.extras = 5; flowers.nextDay = true; flowers.destination = 7; flowers.price = 40;
	(void)Trip(flowers, "flowers");
	CoopFlowerOrder readFlowers;
	CHECK(ReadCoopLaptopOrder(WriteCoopLaptopOrder(flowers).bytes(), readFlowers) && readFlowers.bouquet == 9 &&
		readFlowers.extras == 5 && readFlowers.nextDay && readFlowers.destination == 7 && readFlowers.price == 40,
		"the whole form arrives");

	CoopPmcOrder team;
	team.regulars = 12; team.veterans = 3; team.sector = 255; team.price = 98765;
	(void)Trip(team, "a team of the company");
	CoopPmcOrder readTeam;
	CHECK(ReadCoopLaptopOrder(WriteCoopLaptopOrder(team).bytes(), readTeam) && readTeam.regulars == 12 &&
		readTeam.veterans == 3 && readTeam.sector == 255 && readTeam.price == 98765, "everyone of a team arrives");
	CoopIntelOrder intel;
	intel.what = CoopIntelOrder::Line; intel.number = 127; intel.text = 14; intel.price = 50;
	(void)Trip(intel, "a line of the intel market");
	CoopIntelOrder readIntel;
	CHECK(ReadCoopLaptopOrder(WriteCoopLaptopOrder(intel).bytes(), readIntel) && readIntel.what == CoopIntelOrder::Line &&
		readIntel.number == 127 && readIntel.text == 14 && readIntel.price == 50, "with all of what it said");
	CoopPhotoOrder photo;
	photo.photo = 209;
	CHECK(Trip(photo, "a photo").size() == 1, "a photo is its number");

	CoopWhoOrder who;
	who.subscribe = true; who.price = 2000;
	CHECK(Trip(who, "a subscription").size() == 5, "a subscription is yes or no and a price");
	CoopMilitiaDismissOrder leaves;
	leaves.militia = 70000;
	CHECK(Trip(leaves, "one of the militia").size() == 4, "the militia are a long list");
	CoopFactoriesOrder factories;
	factories.lines = {{28, 23, 0, true}, {255, 254, 9, false}};
	(void)Trip(factories, "two switches");
	CoopFactoriesOrder readFactories;
	CHECK(ReadCoopLaptopOrder(WriteCoopLaptopOrder(factories).bytes(), readFactories) && readFactories.lines.size() == 2 &&
		readFactories.lines[0].on && readFactories.lines[1].sector == 255 && readFactories.lines[1].facility == 254 &&
		readFactories.lines[1].line == 9 && !readFactories.lines[1].on, "every switch stays with its line");
	factories.lines.resize(CoopFactoriesOrder::MaximumLines);
	CHECK(WriteCoopLaptopOrder(factories).size() <= MaximumCoopBookOrderBytes, "every factory of a large campaign is one order");
	factories.lines.resize(CoopFactoriesOrder::MaximumLines + 1);
	CHECK(!ReadCoopLaptopOrder(WriteCoopLaptopOrder(factories).bytes(), readFactories) && readFactories.lines.size() == 2,
		"more are none");

	CoopBobbyRayOrder cart;
	cart.destination = 9; cart.service = 2; cart.price = 20000;
	cart.items.push_back({500, 3, 2, false});
	cart.items.push_back({65535, 1, 255, true});
	(void)Trip(cart, "a cart");
	CoopBobbyRayOrder readCart;
	CHECK(ReadCoopLaptopOrder(WriteCoopLaptopOrder(cart).bytes(), readCart) && readCart.items.size() == 2 &&
		readCart.items[1].item == 65535 && readCart.items[1].place == 1 && readCart.items[1].count == 255 &&
		readCart.items[1].used && !readCart.items[0].used, "a cart's rows stay apart");
	cart.items.resize(CoopBobbyRayOrder::MaximumItems);
	CHECK(WriteCoopLaptopOrder(cart).size() <= MaximumCoopBookOrderBytes, "stock's largest cart is one order");
	cart.items.resize(CoopBobbyRayOrder::MaximumItems + 1);
	CHECK(!ReadCoopLaptopOrder(WriteCoopLaptopOrder(cart).bytes(), readCart) && readCart.items.size() == 2,
		"a larger one is none");

	CoopLaptopSeenOrder seen;
	CHECK(seen.empty(), "nothing seen is no order");
	seen.told = CoopLaptopSeenOrder::NewMercs | CoopLaptopSeenOrder::FloMarried;
	seen.mercVisits = 2; seen.bookmarks = 1u << 5; seen.removedBookmarks = 1u << 7; seen.mourned = {40, 41};
	CHECK(!seen.empty(), "something seen is one");
	(void)Trip(seen, "what a player saw");
	seen.mourned.assign(CoopLaptopSeenOrder::MaximumMourned + 1, 1);
	CoopLaptopSeenOrder readSeen;
	CHECK(!ReadCoopLaptopOrder(WriteCoopLaptopOrder(seen).bytes(), readSeen) && readSeen.empty(), "a longer list is refused");
}

// The numbers are the contract between a client and a server of the same build.
void Kinds()
{
	std::set<std::uint16_t> kinds;
	for (unsigned number = 0; number <= static_cast<unsigned>(CoopLaptopOrder::HandInPhoto); ++number)
	{
		const std::uint16_t kind = CoopLaptopOrderKind(static_cast<CoopLaptopOrder>(number));
		CHECK(CoopBookOrderChapter(kind) == CoopBookChapter::Laptop, "an order of the laptop belongs to its chapter");
		kinds.insert(kind);
	}
	CHECK(kinds.size() == 15, "every order has its own number");
	for (const CoopLaptopOrder order : {CoopLaptopOrder::SubscribeWho, CoopLaptopOrder::SwitchFactories, CoopLaptopOrder::DismissMilitia})
	{
		const std::uint16_t kind = CoopLaptopOrderKind(order);
		CHECK(CoopBookOrderChapter(kind) == CoopBookChapter::LaptopOrders2, "and what does not fit the chapter has a second one");
		kinds.insert(kind);
	}
	CHECK(kinds.size() == 18, "with numbers of its own too");
}

// Palette names travel as short plain strings.
void Letters()
{
	CoopBookWriter to;
	CoopOrderOut out(to);
	out.text(std::string("BLACKHAIR"), 29);
	out.text(std::string(), 29);
	out.text(std::string(40, 'A'), 29);
	CoopBookReader from(to.bytes());
	CoopOrderIn in(from);
	std::string first, second, third;
	in.text(first, 29); in.text(second, 29); in.text(third, 29);
	CHECK(in.done() && first == "BLACKHAIR" && second.empty() && third == std::string(29, 'A'), "names arrive, cut at their length");
	CoopBookReader again(to.bytes());
	CoopOrderIn narrow(again);
	narrow.text(first, 4);
	CHECK(!narrow.done() && first.empty(), "a name that is too long is refused");
}
}

int main()
{
	Orders();
	Kinds();
	Letters();
	if (!failures) std::puts("co-op laptop orders: all right");
	return failures ? 1 : 0;
}
