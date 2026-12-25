#include <Multiplayer/CoopVehicles.h>
#include <Ja2/CoopClientSayings.h>
#include <Ja2/FullEngineCoopClientMapHelicopter.h>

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
	heli.pilotVoice = 97; heli.pilotFace = 98; heli.pilotName = L"Skyrider";
	page.question = {9, CoopVehicleQuestionKind::WaldoRepair, 1500, 12, L"Waldo"};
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
	CHECK(heli.pilotVoice == 97 && heli.pilotFace == 98 && heli.pilotName == L"Skyrider", "his voice and face");
	CHECK(read->question.number == 9 && read->question.price == 1500 && read->question.hours == 12 && read->question.who == L"Waldo", "and Waldo's offer");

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
	std::vector<CoopVehicleSaying> said(3);
	said[0].number = 4; said[0].profile = 97; said[0].quote = 12;
	said[1].number = 5; said[1].profile = 97; said[1].quote = 13;
	said[2].number = 9; said[2].profile = 185; said[2].quote = 1; said[2].voice = 186; said[2].face = 187;
	said[2].name = L"Waldo"; said[2].text = L"She's fixed."; said[2].x = 335; said[2].y = 117;
	std::vector<CoopVehicleSaying> read;
	CoopBookWriter out;
	CHECK(WriteCoopVehicleSayings(said, out) && ReadCoopVehicleSayings(out.bytes(), read) && read.size() == 3 &&
		read[2].number == 9 && read[2].profile == 185 && read[1].quote == 13 && read[2].voice == 186 && read[2].face == 187 &&
		read[2].name == L"Waldo" && read[2].text == L"She's fixed." && read[0].text.empty(), "what was said, by whom and in which voice");
	CHECK(read[0].x == 320 && read[0].y == 40 && read[2].x == 335 && read[2].y == 117, "and where on the map their face appears");
	auto twice = said, unnumbered = said, outside = said;
	twice[2].number = 5; unnumbered[0].number = 0; outside[1].x = 641;
	CoopBookWriter wrong;
	CHECK(!WriteCoopVehicleSayings(twice, wrong) && !WriteCoopVehicleSayings(unnumbered, wrong), "every line once");
	CHECK(!WriteCoopVehicleSayings(outside, wrong), "no face beside the map");
	CHECK(!ReadCoopVehicleSayings({}, read) && !ReadCoopVehicleSayings({9, 0, 1}, read) && read.size() == 3, "wrong bytes say nothing");
	CoopBookWriter silence;
	CHECK(WriteCoopVehicleSayings({}, silence) && ReadCoopVehicleSayings(silence.bytes(), read) && read.empty(), "silence");
}

// Which of those lines a client plays.
void Hearing()
{
	const auto line = [](std::uint32_t number) { CoopVehicleSaying one; one.number = number; one.quote = static_cast<std::uint16_t>(number); return one; };
	std::vector<CoopVehicleSaying> page{line(4), line(5)};
	CoopClientSayings heard;
	CoopVehicleSaying next;
	heard.follow(&page);
	CHECK(!heard.take(next), "what was said before it came is over");
	page.push_back(line(6)); page.push_back(line(8));
	heard.follow(&page);
	heard.follow(&page);
	CHECK(heard.take(next) && next.number == 6 && heard.take(next) && next.number == 8 && !heard.take(next), "each new line once, in order");
	page.erase(page.begin(), page.begin() + 3);
	heard.follow(&page);
	CHECK(!heard.take(next), "an old line that stays is not new");
	page = {line(9)};
	heard.follow(&page);
	heard.follow(nullptr);
	CHECK(!heard.take(next), "a lost connection takes away what still waited");
	page = {line(2)};
	heard.follow(&page);
	page.push_back(line(3));
	heard.follow(&page);
	CHECK(heard.take(next) && next.number == 3 && !heard.take(next), "another server counts from the start again");
}

// Skyrider's way, clicked together as on stock's airspace map.
void Plot()
{
	using Plotter = FullEngineCoopClientMapHelicopter;
	using Say = Plotter::Say;
	using Sector = CoopVehicleSector;
	// Straight west or east, then north or south; nobody flies to row P.
	const Plotter::Search search = [](Sector from, Sector to, Plotter::Way& way) {
		way.clear();
		if (to.y == 16) return false;
		while (from != to)
		{
			if (from.x != to.x) from.x = static_cast<std::uint8_t>(from.x < to.x ? from.x + 1 : from.x - 1);
			else from.y = static_cast<std::uint8_t>(from.y < to.y ? from.y + 1 : from.y - 1);
			way.push_back(from);
		}
		return true;
	};
	CoopHelicopter heli;
	heli.owned = true; heli.x = 13; heli.y = 2; heli.sectorMinutes = 10; heli.range = 20; heli.safeCost = 100; heli.unsafeCost = 1000;
	heli.grounded = CoopHelicopterGrounded::No;
	heli.refuel = {{{13, 2}, true}, {{6, 9}, false}};
	heli.setUnsafe({10, 2});

	Plotter plot;
	CHECK(!plot.start(nullptr, 0).taken && !plot.plotting(), "no helicopter, no plot");
	heli.grounded = CoopHelicopterGrounded::OwedMoney;
	CHECK(plot.start(&heli, 2).say == Say::WhyNot && !plot.plotting(), "he says why he does not fly");
	heli.grounded = CoopHelicopterGrounded::No; heli.mercsBelow = 3;
	CHECK(plot.start(&heli, 0).say == Say::EmptyHelp && !plot.plotting(), "first the hint that nobody got in");
	CHECK(plot.start(&heli, 0).say == Say::Hi && plot.plotting() && !plot.confirming(), "only once: he may fly empty");
	auto click = plot.leftClick(heli, {13, 2}, search);
	CHECK(click.taken && click.say == Say::Unchanged && click.order.empty() && !plot.plotting(), "his own sector without a way changes nothing");

	// Two legs and the confirming click.
	(void)plot.start(&heli, 1);
	CHECK(plot.leftClick(heli, {11, 2}, search).say == Say::ClickAgain && plot.confirming() && plot.way().size() == 3, "the first leg");
	CHECK(plot.leftClick(heli, {9, 2}, search).say == Say::EnemyAirspace && plot.way().size() == 5,
		"the next one goes on from its end, and he warns at once when it crosses the enemy's air");
	const auto figures = plot.figures(heli, {9, 4}, search);
	CHECK(figures.sectors == 6 && figures.safe == 5 && figures.unsafe == 1 && figures.cost == 1500 && figures.minutes == 60 &&
		figures.fuel == 14 && figures.refuel == 6 && figures.way.size() == 7, "the box counts the leg to the mouse too");
	CHECK(plot.leftClick(heli, {9, 3}, search).say == Say::EnemyAirspace, "and as long as the way does");
	CHECK(plot.leftClick(heli, {3, 9}, search).say == Say::TooFar && plot.way().size() == 6, "he must reach fuel from the end");
	CHECK(plot.leftClick(heli, {9, 16}, search).say == Say::Nothing && plot.way().size() == 6, "there is no way there");
	click = plot.leftClick(heli, {9, 3}, search);
	CHECK(click.order.size() == 6 && click.order.front() == Sector{13, 2} && click.order.back() == Sector{9, 3} && !plot.plotting(),
		"the last sector again sends the whole way");
	CHECK(ValidCoopHelicopterWay(click.order), "which the server can read");

	// Shorten, then give up; the way he flies stays.
	heli.way = click.order;
	(void)plot.start(&heli, 1);
	CHECK(plot.way() == heli.way && !plot.confirming(), "a new plot goes on from the way he has");
	click = plot.rightClick(heli, {11, 2});
	CHECK(click.say == Say::Shortened && plot.way().size() == 3 && plot.end() == Sector{11, 2} && plot.confirming(), "a right click on the way cuts it there");
	click = plot.rightClick(heli, {5, 5});
	CHECK(click.taken && click.order.empty() && !plot.plotting(), "anywhere else gives up");
	(void)plot.start(&heli, 1);
	click = plot.rightClick(heli, {13, 2});
	CHECK(click.say == Say::Canceled && click.order == Plotter::Way{{13, 2}} && !plot.plotting(), "on his own sector it takes his way back");
	heli.way.clear();
	(void)plot.start(&heli, 1);
	(void)plot.leftClick(heli, {11, 2}, search);
	click = plot.rightClick(heli, {13, 2});
	CHECK(click.say == Say::Canceled && click.order.empty() && !plot.plotting(), "without one there is nothing to send");
	CHECK(!plot.rightClick(heli, {13, 2}).taken && !plot.leftClick(heli, {13, 2}, search).taken, "without a plot the clicks are not his");

	// He flies on while the player thinks.
	heli.way = {{13, 2}, {12, 2}, {11, 2}, {10, 2}};
	(void)plot.start(&heli, 1);
	heli.x = 11;
	CHECK(!plot.follow(&heli) && plot.way().size() == 2 && plot.way().front() == Sector{11, 2}, "what he has behind him is gone");
	heli.x = 14;
	CHECK(plot.follow(&heli) && !plot.plotting(), "somebody sent him elsewhere: the plot is over");
	heli.x = 13; heli.way.clear();
	(void)plot.start(&heli, 1);
	heli.grounded = CoopHelicopterGrounded::UnderRepair;
	CHECK(plot.follow(&heli) && !plot.plotting() && !plot.follow(&heli), "nor does it outlast his flying days");
	heli.next = {12, 2};
	CHECK(Plotter::Over(heli) == Sector{13, 2}, "his picture");
	heli.overNext = true;
	CHECK(Plotter::Over(heli) == Sector{12, 2}, "is over the next sector from half way");
	heli.refuel.clear();
	CHECK(Plotter::refuelDistance(heli, {13, 2}, search) == 9999, "no place to refuel");
}
}

int main()
{
	Page();
	Rules();
	Orders();
	Sayings();
	Hearing();
	Plot();
	if (!failures) std::printf("coop vehicles: all checks passed\n");
	return failures ? 1 : 0;
}
