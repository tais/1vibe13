#include <Multiplayer/CoopVehicles.h>

#include <cstdio>
#include <memory>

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

TacticalEntityId Merc(std::uint16_t slot) { return {slot, 7u + slot}; }

CoopVehiclesPage Example()
{
	CoopVehiclesPage page;
	CoopVehicle hummer;
	hummer.id = 2; hummer.type = 160; hummer.x = 13; hummer.y = 4; hummer.usable = true;
	hummer.body = Merc(150); hummer.group = {21, 3}; hummer.fuel = 87; hummer.health = 60; hummer.mostHealth = 100;
	hummer.seats = 6; hummer.driver = 0; hummer.riders[0] = Merc(1); hummer.riders[4] = Merc(5);
	CoopVehicle air;
	air.id = 5; air.type = 163; air.x = 13; air.y = 2; air.usable = true; air.between = true;
	air.group = {22, 1}; air.seats = 6; air.riders[1] = Merc(2);
	page.vehicles = {hummer, air};
	CoopHelicopter& heli = page.helicopter;
	heli.owned = true; heli.vehicle = 5; heli.x = 13; heli.y = 2; heli.next = {12, 2};
	heli.airborne = true; heli.grounded = CoopHelicopterGrounded::No; heli.mercsBelow = 4; heli.hits = 1;
	heli.range = 25; heli.flown = 6; heli.sectorMinutes = 10; heli.safeCost = 100; heli.unsafeCost = 1000; heli.bill = 600;
	heli.way = {{13, 2}, {12, 2}, {12, 3}};
	heli.refuel = {{{13, 2}, true}, {{6, 9}, false}};
	heli.pointed = {{4, 15}};
	heli.setUnsafe({12, 3}); heli.setUnsafe({16, 16}); heli.setUnsafe({1, 1});
	page.question = {9, CoopVehicleQuestionKind::WaldoRepair, 1500, 12};
	return page;
}

void Page()
{
	const auto page = std::make_unique<CoopVehiclesPage>(Example());
	CHECK(ValidCoopVehiclesPage(*page), "the example is a page");
	CoopBookWriter out;
	CHECK(WriteCoopVehiclesPage(*page, out) && out.size() < 400, "a small page");
	auto read = std::make_unique<CoopVehiclesPage>();
	CHECK(ReadCoopVehiclesPage(out.bytes(), *read), "there");
	CoopBookWriter back;
	CHECK(WriteCoopVehiclesPage(*read, back) && back.bytes() == out.bytes(), "and back, every field");
	const CoopVehicle* const hummer = read->find(2);
	CHECK(hummer && hummer->aboard() == 2 && hummer->seatOf(Merc(5)) == 4 && hummer->seatOf(Merc(2)) == CoopVehicle::NoSeat &&
		hummer->seatOf({}) == CoopVehicle::NoSeat && hummer->driver == 0 && hummer->fuel == 87, "who sits where");
	CHECK(read->find(3) == nullptr && read->carrying(Merc(2)) == read->find(5) && read->carrying(Merc(150)) == hummer &&
		read->carrying(Merc(9)) == nullptr && read->carrying({}) == nullptr, "the vehicle of a merc, or the vehicle itself");
	const CoopHelicopter& heli = read->helicopter;
	CHECK(heli.unsafe({12, 3}) && heli.unsafe({16, 16}) && heli.unsafe({1, 1}) && !heli.unsafe({12, 2}) && !heli.unsafe({0, 3}),
		"the airspace, sector by sector");
	CHECK(heli.price(heli.way) == 1100 && heli.price({{13, 2}}) == 0 && heli.price({}) == 0,
		"a way costs what stock charges for each sector it enters");
	CHECK(read->question.number == 9 && read->question.price == 1500 && read->question.hours == 12, "and Waldo's offer");

	// Cut off anywhere, or with something behind it, it is no page and changes nothing.
	read->question.number = 77;
	for (std::size_t size = 0; size < out.size(); ++size)
		CHECK(!ReadCoopVehiclesPage(std::vector<std::uint8_t>(out.bytes().begin(), out.bytes().begin() + size), *read),
			"a cut page is refused");
	auto longer = out.bytes();
	longer.push_back(0);
	CHECK(!ReadCoopVehiclesPage(longer, *read) && read->question.number == 77, "and so is one with a tail");
	// Any single wrong byte gives a valid page or none at all.
	for (std::size_t at = 0; at < out.size(); ++at)
		for (const std::uint8_t wrong : {std::uint8_t(0), std::uint8_t(1), std::uint8_t(0x7F), std::uint8_t(0xFF)})
		{
			auto bytes = out.bytes();
			bytes[at] = wrong;
			CoopVehiclesPage other;
			if (ReadCoopVehiclesPage(bytes, other)) CHECK(ValidCoopVehiclesPage(other), "what is read is sound");
		}
	CoopVehiclesPage nothing;
	CoopBookWriter empty;
	CHECK(WriteCoopVehiclesPage(nothing, empty) && ReadCoopVehiclesPage(empty.bytes(), *read) && read->vehicles.empty() &&
		!read->helicopter.owned && !read->question.number, "a team without a vehicle");
}

void Rules()
{
	const auto wrong = [](auto change) {
		const auto page = std::make_unique<CoopVehiclesPage>(Example());
		change(*page);
		CoopBookWriter out;
		return !WriteCoopVehiclesPage(*page, out) && out.bytes().empty();
	};
	CHECK(wrong([](CoopVehiclesPage& p) { p.vehicles[0].x = 17; }), "off the map");
	CHECK(wrong([](CoopVehiclesPage& p) { p.vehicles[0].riders[1] = Merc(1); }), "one merc in two seats");
	CHECK(wrong([](CoopVehiclesPage& p) { p.vehicles[0].riders[2] = p.vehicles[0].body; }), "a car inside itself");
	CHECK(wrong([](CoopVehiclesPage& p) { p.vehicles[0].riders[8] = Merc(8); }), "a seat it does not have");
	CHECK(wrong([](CoopVehiclesPage& p) { p.vehicles[0].driver = 3; }), "an empty driver's seat drives");
	CHECK(wrong([](CoopVehiclesPage& p) { p.vehicles[1].id = 2; }), "two vehicles with one number");
	CHECK(wrong([](CoopVehiclesPage& p) { p.vehicles[0].health = 101; }), "better than new");
	CHECK(wrong([](CoopVehiclesPage& p) { p.helicopter.way[2] = {13, 3}; }), "a diagonal step");
	CHECK(wrong([](CoopVehiclesPage& p) { p.helicopter.sectorMinutes = 0; }), "no time at all");
	CHECK(wrong([](CoopVehiclesPage& p) { p.question.kind = CoopVehicleQuestionKind::None; }), "a question about nothing");
	CHECK(wrong([](CoopVehiclesPage& p) { p.question.number = 0; }), "a question without a number");
}

void Orders()
{
	CHECK(CoopBookOrderChapter(CoopVehicleBoardOrder) == CoopBookChapter::Vehicles && CoopVehicleBoardOrder != CoopHelicopterFlyOrder &&
		CoopHelicopterFlyOrder != CoopVehicleAnswerOrder, "orders of the chapter Vehicles");
	CoopBookWriter board;
	CoopVehicleBoarding boarding;
	CHECK(WriteCoopVehicleBoarding({Merc(4), 3}, board) && ReadCoopVehicleBoarding(board.bytes(), boarding) &&
		boarding.merc == Merc(4) && boarding.vehicle == 3, "who gets into which vehicle");
	CoopBookWriter nobody;
	CHECK(!WriteCoopVehicleBoarding({{}, 3}, nobody) && !ReadCoopVehicleBoarding({}, boarding) &&
		!ReadCoopVehicleBoarding(std::vector<std::uint8_t>(7, 0xFF), boarding) && boarding.vehicle == 3, "nobody gets in nowhere");

	std::vector<CoopVehicleSector> way{{13, 2}, {13, 3}, {12, 3}}, read;
	CoopBookWriter flight;
	CHECK(WriteCoopHelicopterFlight(way, flight) && ReadCoopHelicopterFlight(flight.bytes(), read) && read == way, "a way");
	CoopBookWriter stay;
	CHECK(WriteCoopHelicopterFlight({{13, 2}}, stay) && ReadCoopHelicopterFlight(stay.bytes(), read) && read.size() == 1,
		"its own sector alone: stay");
	CoopBookWriter none, jump, still, endless;
	CHECK(!WriteCoopHelicopterFlight({}, none) && !WriteCoopHelicopterFlight({{13, 2}, {11, 2}}, jump) &&
		!WriteCoopHelicopterFlight({{13, 2}, {13, 2}}, still), "no jumps");
	std::vector<CoopVehicleSector> longWay;
	for (std::size_t step = 0; step <= MaximumCoopHelicopterWay; ++step)
		longWay.push_back({static_cast<std::uint8_t>(5 + step % 2), 5});
	CHECK(!WriteCoopHelicopterFlight(longWay, endless), "nor forever");
	longWay.pop_back();
	CHECK(WriteCoopHelicopterFlight(longWay, endless) && endless.size() <= MaximumCoopBookOrderBytes, "the longest one fits an order");
	CHECK(!ReadCoopHelicopterFlight({}, read) && !ReadCoopHelicopterFlight({0, 0}, read) && !ReadCoopHelicopterFlight({1, 0, 17, 3}, read) &&
		!ReadCoopHelicopterFlight({2, 0, 3, 3}, read) && read.size() == 1, "wrong bytes are no way");

	CoopBookWriter answer;
	std::uint32_t question = 0;
	bool yes = false;
	CHECK(WriteCoopVehicleAnswer(12, true, answer) && ReadCoopVehicleAnswer(answer.bytes(), question, yes) && question == 12 && yes, "an answer");
	CoopBookWriter noQuestion;
	CHECK(!WriteCoopVehicleAnswer(0, true, noQuestion) && !ReadCoopVehicleAnswer({0, 0, 0, 0, 1}, question, yes) &&
		!ReadCoopVehicleAnswer({5, 0, 0, 0, 2}, question, yes) && question == 12, "to a question");
}

void Sayings()
{
	const std::vector<CoopVehicleSaying> said{{4, 97, 12}, {5, 97, 13}, {9, 185, 1}};
	std::vector<CoopVehicleSaying> read;
	CoopBookWriter out;
	CHECK(WriteCoopVehicleSayings(said, out) && ReadCoopVehicleSayings(out.bytes(), read) && read.size() == 3 &&
		read[2].number == 9 && read[2].profile == 185 && read[1].quote == 13, "what was said");
	CoopBookWriter wrong;
	CHECK(!WriteCoopVehicleSayings({{5, 1, 1}, {5, 1, 2}}, wrong) && !WriteCoopVehicleSayings({{0, 1, 1}}, wrong), "every line once");
	CHECK(!ReadCoopVehicleSayings({}, read) && !ReadCoopVehicleSayings({9, 0, 1}, read) && read.size() == 3, "wrong bytes say nothing");
	CoopBookWriter silence;
	CHECK(WriteCoopVehicleSayings({}, silence) && ReadCoopVehicleSayings(silence.bytes(), read) && read.empty(), "silence");
}
}

int main()
{
	Page();
	Rules();
	Orders();
	Sayings();
	if (!failures) std::printf("coop vehicles: all checks passed\n");
	return failures ? 1 : 0;
}
