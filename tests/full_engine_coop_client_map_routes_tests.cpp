#include <Ja2/FullEngineCoopClientMilitiaBox.h>
#include <Ja2/FullEngineCoopClientMoveBox.h>

#include <cstdio>
#include <memory>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

using Move = FullEngineCoopClientMoveBox;
using Militia = FullEngineCoopClientMilitiaBox;
constexpr CoopRouteSector A9{9, 1};

Move::Person Merc(std::uint16_t slot, std::int8_t squad, std::uint8_t group)
{
	Move::Person person;
	person.actor = {slot, 1};
	person.squad = squad;
	person.group = {group, 1};
	person.maySend = person.mayTake = true;
	return person;
}

// Two in the first squad, one in the second, and a patient.
std::vector<Move::Person> People()
{
	return {Merc(1, 0, 10), Merc(2, 0, 10), Merc(3, 1, 11), Merc(4, -1, 12)};
}
// The box's lines for them.
enum Lines : std::size_t { Title, Space, All, First, Ira, Dimitri, Second, Barry, Other, Fox, Space2, Plot, Cancel, LineCount };

void MoveBoxLines()
{
	using Kind = Move::LineKind;
	Move box;
	CHECK(!box.open(A9, {}) && !box.isOpen(), "a sector with nobody has no box");
	CHECK(box.open(A9, People()) && box.isOpen() && box.sector() == A9, "somebody there: it opens");
	const auto lines = box.lines();
	const Kind kinds[] = {Kind::Title, Kind::Blank, Kind::All, Kind::Squad, Kind::Merc, Kind::Merc, Kind::Squad, Kind::Merc,
		Kind::OtherHeader, Kind::OtherMerc, Kind::Blank, Kind::Blank, Kind::Cancel};
	bool same = lines.size() == LineCount;
	for (std::size_t i = 0; same && i < LineCount; ++i) same = lines[i].kind == kinds[i] && !lines[i].marked && !lines[i].column;
	CHECK(same, "stock's lines in stock's order, nobody marked and nothing to plot yet");
	CHECK(lines[Dimitri].index == 1 && lines[Barry].index == 2 && lines[Fox].index == 3, "each merc under their own squad");
	CHECK(box.click(Title, 1000) == Move::Answer::None && box.click(Plot, 2000) == Move::Answer::None &&
		box.click(LineCount, 3000) == Move::Answer::None, "the title, a blank line and nothing at all take no click");
	CHECK(box.click(Cancel, 4000) == Move::Answer::Closed && !box.isOpen(), "Cancel closes it");

	Move one;
	CHECK(one.open(A9, {Merc(1, 3, 10)}) && one.lines()[2].kind == Kind::Squad, "one squad needs no line for all of them");

	// A crowd: more columns, none longer than a box can draw.
	std::vector<Move::Person> crowd;
	for (std::uint16_t i = 0; i < 90; ++i) crowd.push_back(Merc(static_cast<std::uint16_t>(i + 1), static_cast<std::int8_t>(i / 10), static_cast<std::uint8_t>(i / 10 + 1)));
	for (std::uint16_t i = 0; i < 40; ++i) crowd.push_back(Merc(static_cast<std::uint16_t>(i + 101), -1, 100));
	CHECK(box.open(A9, crowd), "a crowd opens too");
	std::size_t perColumn[Move::Columns]{}, mercs = 0;
	for (const auto& line : box.lines())
	{
		if (line.column < Move::Columns) ++perColumn[line.column];
		mercs += line.kind == Kind::Merc || line.kind == Kind::OtherMerc ? 1u : 0u;
	}
	CHECK(mercs == 130 && perColumn[1] != 0, "nobody is left out");
	for (const std::size_t count : perColumn) CHECK(count <= 61, "a column is no longer than a box");
}

void MoveBoxChoices()
{
	Move box;
	(void)box.open(A9, People());
	CHECK(box.click(First, 1000) == Move::Answer::Changed && box.goes(0) && box.goes(1) && !box.goes(2) && box.lines()[First].marked &&
		box.lines()[Plot].kind == Move::LineKind::Plot, "a squad is marked with all its mercs, and the route can be plotted");
	auto going = box.going();
	CHECK(!going.parts && going.groups.size() == 1 && going.groups[0].slot == 10 && going.leader.slot == 1 &&
		going.split.sector == A9, "a whole squad goes as it is");
	CHECK(box.click(First, 1100) == Move::Answer::Go, "a second click at once sends them");
	CHECK(box.click(Ira, 2000) == Move::Answer::Changed && !box.goes(0) && box.goes(1), "a merc of it stays");
	going = box.going();
	CHECK(going.parts && going.split.squads.size() == 1 && going.split.squads[0] == 0 && going.split.going.size() == 1 &&
		going.split.going[0].slot == 2 && going.leader.slot == 2, "so the squad must part");
	CHECK(box.click(Dimitri, 3000) == Move::Answer::Changed && !box.any() && !box.lines()[First].marked, "the last one too: the squad stays");
	CHECK(box.click(Ira, 4000) == Move::Answer::Changed && box.goes(0) && !box.lines()[First].marked, "one merc alone");
	going = box.going();
	CHECK(going.parts && going.split.squads.empty() && going.split.going.size() == 1, "leaves the squad");
	CHECK(box.click(Dimitri, 5000) == Move::Answer::Changed && box.lines()[First].marked && !box.going().parts, "all of them: the squad goes");
	CHECK(box.click(All, 6000) == Move::Answer::Changed && box.goes(2) && box.going().groups.size() == 2, "Select all marks every squad");
	CHECK(!box.goes(3), "but not the others");
	CHECK(box.click(All, 7000) == Move::Answer::Changed && !box.any(), "and once more none");
	CHECK(box.click(Other, 8000) == Move::Answer::Changed && box.goes(3) && box.lines()[Other].marked && box.going().parts,
		"the others leave their work and become a squad");
	CHECK(box.click(Other, 9000) == Move::Answer::Changed && !box.goes(3), "or stay");
	CHECK(box.click(Fox, 10000) == Move::Answer::Changed && box.goes(3) && box.click(Plot, 11000) == Move::Answer::Go, "one by one as well");
}

void MoveBoxRefusals()
{
	auto people = People();
	people[1].reason = 5;
	Move box;
	(void)box.open(A9, people);
	CHECK(box.click(First, 1000) == Move::Answer::Refused && box.why() == Move::Why::Stock && box.whom().actor.slot == 2 &&
		box.whom().reason == 5 && box.goes(0) && !box.goes(1) && !box.lines()[First].marked, "who cannot travel stays, and stock says why");
	CHECK(box.click(Dimitri, 2000) == Move::Answer::Refused && box.why() == Move::Why::Stock && !box.goes(1), "also asked alone");

	people = People();
	people[0].maySend = people[1].maySend = people[0].mayTake = people[1].mayTake = false;
	(void)box.open(A9, people);
	CHECK(box.click(First, 1000) == Move::Answer::Refused && box.why() == Move::Why::NotYourSquad && !box.any(), "another player's squad stays");
	CHECK(box.click(Ira, 2000) == Move::Answer::Refused && box.why() == Move::Why::NotYourMerc && !box.any(), "and so do their mercs");
	// Mercs of both players in one squad: either may send it, each takes out only their own.
	people[0].maySend = people[1].maySend = true; people[0].mayTake = true;
	(void)box.open(A9, people);
	CHECK(box.click(First, 1000) == Move::Answer::Changed && box.click(Dimitri, 2000) == Move::Answer::Refused && box.goes(1) &&
		box.click(Ira, 3000) == Move::Answer::Changed && !box.goes(0), "a squad of both goes, and only the own merc leaves it");

	people = People();
	people.push_back(Merc(5, -1, 13));
	people[4].reason = 6;
	(void)box.open(A9, people);
	CHECK(box.click(Other, 1000) == Move::Answer::Refused && box.why() == Move::Why::SomeOthers && box.goes(3) && !box.goes(4),
		"of the others those go who can");

	// A squad that left the sector already takes a route of its own.
	people = People();
	people[2].betweenSectors = true;
	(void)box.open(A9, people);
	CHECK(box.click(Barry, 1000) == Move::Answer::Refused && box.why() == Move::Why::OnTheMove, "nobody leaves a squad on the road");
	(void)box.click(All, 2000);
	const auto going = box.going();
	CHECK(going.groups.size() == 1 && going.groups[0].slot == 10 && !going.betweenSectors && !going.parts, "and it does not go with those who stand");
	(void)box.click(First, 3000);
	CHECK(box.going().betweenSectors && box.going().groups.size() == 1 && box.going().groups[0].slot == 11 && !box.going().parts, "it goes alone");
}

// The first squad's Ira, Dimitri and Vicki in the Hummer, and Fox under "Other".
void MoveBoxCars()
{
	using Kind = Move::LineKind;
	constexpr std::int16_t Hummer = 3;
	const auto rider = [](std::uint16_t slot) {
		Move::Person person = Merc(slot, -1, 20);
		person.vehicle = Hummer;
		return person;
	};
	const std::vector<Move::Person> people{Merc(1, 0, 10), rider(2), rider(3), Merc(4, -1, 12)};
	const std::vector<Move::Vehicle> cars{{Hummer, true, {}}};
	enum Lines : std::size_t { Title, Space, First, Ira, Car, Dimitri, Vicki, Other, Fox, Space2, Plot, Cancel, LineCount };
	const Kind kinds[] = {Kind::Title, Kind::Blank, Kind::Squad, Kind::Merc, Kind::Vehicle, Kind::Rider, Kind::Rider,
		Kind::OtherHeader, Kind::OtherMerc, Kind::Blank, Kind::Blank, Kind::Cancel};
	Move box;
	CHECK(box.open(A9, people, cars), "people and a car");
	auto lines = box.lines();
	bool same = lines.size() == LineCount;
	for (std::size_t i = 0; same && i < LineCount; ++i) same = lines[i].kind == kinds[i] && !lines[i].marked;
	CHECK(same && lines[Car].index == 0 && lines[Vicki].index == 2, "the cars stand between the squads and the others, and nobody goes yet");

	CHECK(box.click(Car, 1000) == Move::Answer::Changed && box.goes(1) && box.goes(2) && !box.goes(0) && box.lines()[Car].marked,
		"a car goes with everybody in it");
	auto going = box.going();
	CHECK(!going.parts && going.groups.size() == 1 && going.groups[0].slot == 20 && going.together.size() == 2, "and needs no parting");
	CHECK(box.click(Dimitri, 2000) == Move::Answer::Changed && !box.goes(1) && box.lines()[Car].marked, "one gets out");
	going = box.going();
	CHECK(going.parts && going.split.vehicles.size() == 1 && going.split.vehicles[0] == Hummer && going.split.squads.empty() &&
		going.split.going.size() == 1 && going.together.size() == 1 && going.leader.slot == 3, "so the server lets them out first");
	CHECK(box.click(Vicki, 3000) == Move::Answer::Changed && !box.any() && !box.lines()[Car].marked, "without anybody the car stays");
	CHECK(box.click(Vicki, 4000) == Move::Answer::Changed && box.goes(2) && !box.lines()[Car].marked, "who goes alone leaves the car behind, as in stock");
	going = box.going();
	CHECK(going.parts && going.split.vehicles.empty() && going.split.going.size() == 1, "and walks");

	// A squad and a car do not go together: the first in the list leads.
	CHECK(box.click(Vicki, 5000) == Move::Answer::Changed && box.click(Car, 6000) == Move::Answer::Changed &&
		box.click(First, 7000) == Move::Answer::Changed, "the squad and the car");
	going = box.going();
	CHECK(going.leader.slot == 1 && going.together.size() == 1 && going.groups.size() == 1 && going.groups[0].slot == 10 &&
		!going.parts, "only the leader's go");
	CHECK(box.click(Dimitri, 8000) == Move::Answer::Changed, "but one of the riders is to stay");
	going = box.going();
	CHECK(going.parts && going.together.size() == 1 && going.split.going.size() == 2 && going.split.vehicles.size() == 1,
		"then they part from the car all the same, as stock does before it looks who leads");

	// Who cannot go.
	auto stuck = people;
	stuck[1].reason = 43;
	(void)box.open(A9, stuck, cars);
	CHECK(box.click(Car, 1000) == Move::Answer::Refused && box.whom().actor.slot == 2 && !box.goes(1) && box.goes(2) &&
		box.lines()[Car].marked, "one who cannot stays behind; the car goes with the other");
	stuck[2].reason = 42;
	(void)box.open(A9, stuck, cars);
	CHECK(box.click(Car, 1000) == Move::Answer::Refused && !box.any() && !box.lines()[Car].marked, "with nobody who can the car stays");
	stuck = people;
	stuck[1].maySend = stuck[2].maySend = false;
	(void)box.open(A9, stuck, cars);
	CHECK(box.click(Car, 1000) == Move::Answer::Refused && box.why() == Move::Why::NotYourSquad && !box.any(), "the other player's car stays");
	auto hurt = cars;
	hurt[0].helpless = rider(9);
	hurt[0].helpless.reason = 33;
	(void)box.open(A9, people, hurt);
	CHECK(box.click(Car, 1000) == Move::Answer::Refused && box.whom().actor.slot == 9 && box.goes(1) && box.lines()[Car].marked,
		"somebody unconscious aboard: stock says so, and the car can go");
	CHECK(box.open(A9, {}, hurt) && box.lines().size() == 7 && box.click(2, 1000) == Move::Answer::Refused && !box.any(),
		"a car with nobody but them has its line");

	// The others are neither in a squad nor in a car.
	(void)box.open(A9, people, cars);
	CHECK(box.click(Other, 1000) == Move::Answer::Changed && box.goes(3) && !box.goes(1) && !box.goes(2), "the others are not the riders");
	(void)box.click(Car, 2000);
	auto walks = people;
	walks[2].vehicle = -1; walks[2].squad = 1;
	box.synchronize(walks, cars);
	CHECK(box.goes(1) && !box.goes(2) && box.vehicles()[0].goes, "who got out is asked anew, the car still goes");
	walks[1].vehicle = -1;
	box.synchronize(walks, {});
	CHECK(box.vehicles().empty() && !box.goes(1), "without riders it has no line");

	// On the road nobody gets in or out, but the car takes another way.
	auto road = people;
	road[1].betweenSectors = road[2].betweenSectors = true;
	(void)box.open(A9, road, cars);
	CHECK(box.click(Vicki, 1000) == Move::Answer::Refused && box.why() == Move::Why::OnTheMove && box.click(Car, 2000) == Move::Answer::Changed,
		"a car on the road");
	going = box.going();
	CHECK(going.betweenSectors && !going.parts && going.groups.size() == 1 && going.groups[0].slot == 20, "takes a way of its own");
}

void MoveBoxFollowsTheSector()
{
	Move box;
	auto people = People();
	(void)box.open(A9, people);
	(void)box.click(First, 1000); (void)box.click(Second, 2000);
	people.erase(people.begin());
	box.synchronize(people);
	CHECK(box.people().size() == 3 && box.goes(0) && box.goes(1) && box.lines()[First].marked, "one left: the others stay marked");
	people[0].squad = 1;
	box.synchronize(people);
	CHECK(!box.goes(0) && box.goes(1), "who changed squads is asked anew");
	people[1].reason = 7;
	box.synchronize(people);
	CHECK(!box.any() && !box.squads()[0].goes, "who cannot travel any more stays");
	box.synchronize({});
	CHECK(!box.isOpen(), "nobody left: it closes");
}

void MoveBoxAllOfThisPlayers()
{
	auto people = People();
	people[2].maySend = people[2].mayTake = false;
	Move box;
	(void)box.open(A9, people);
	CHECK(box.click(All, 1000) == Move::Answer::Changed && box.goes(0) && box.goes(1) && !box.goes(2) && box.lines()[First].marked,
		"Select all takes the squads this player may send, without a word about the other's");
	CHECK(box.click(All, 2000) == Move::Answer::Changed && !box.any(), "and once more none of them");
	people[1].reason = 5;
	(void)box.open(A9, people);
	CHECK(box.click(All, 1000) == Move::Answer::Refused && box.why() == Move::Why::Stock && box.whom().actor.slot == 2 && box.goes(0),
		"but it says who of them cannot travel");
	for (Move::Person& person : people) person.maySend = person.mayTake = false;
	(void)box.open(A9, people);
	CHECK(box.click(All, 1000) == Move::Answer::Refused && box.why() == Move::Why::NotYourSquad && !box.any(), "with only the other's it says so");
}

void SquadsApart()
{
	const auto groups = std::make_unique<CoopCampaignGroups>();
	groups->available = true;
	const auto squad = [&](std::uint8_t number, std::initializer_list<std::uint16_t> slots) {
		auto& group = groups->groups[groups->groupCount++];
		group.id = {number, 1};
		group.firstMember = groups->memberCount;
		for (const std::uint16_t slot : slots) { groups->members[groups->memberCount++].actor = {slot, 1}; ++group.memberCount; }
	};
	const auto stands = [](TacticalEntityId) { return true; };
	const std::vector<TacticalEntityId> going{{2, 1}, {4, 1}, {5, 1}};
	squad(10, {1, 2}); squad(11, {4}); squad(12, {5});
	CHECK(FullEngineCoopClientSquadsApart(*groups, going, {4, 1}, stands).empty(), "one stands beside somebody who stays: not apart yet");
	CHECK(FullEngineCoopClientSquadsApart(*groups, going, {4, 1}, [](TacticalEntityId actor) { return actor.slot != 1; }) ==
		(std::vector<StrategicGroupId>{{11, 1}, {10, 1}, {12, 1}}), "whoever lies there does not count, and the leader's squad comes first");
	*groups = {};
	groups->available = true;
	squad(10, {1}); squad(11, {2, 4});
	CHECK(FullEngineCoopClientSquadsApart(*groups, going, {4, 1}, stands).empty(), "somebody is in no squad yet");
	squad(12, {5});
	CHECK(FullEngineCoopClientSquadsApart(*groups, going, {4, 1}, stands) == (std::vector<StrategicGroupId>{{11, 1}, {12, 1}}), "all apart");
}

// A town in the upper left corner: three sectors, the third full.
CoopTownsMilitia Drassen()
{
	CoopTownsMilitia known;
	known.mostPerSector = 20;
	CoopTownMilitia town;
	town.town = 2;
	for (const CoopRouteSector at : {CoopRouteSector{2, 1}, CoopRouteSector{3, 1}, CoopRouteSector{2, 2}})
	{
		CoopTownMilitiaSector sector;
		sector.sector = at;
		sector.training = sector.peaceful = sector.controlled = true;
		town.sectors.push_back(sector);
	}
	town.sectors[0].count = {3, 2, 1};
	town.sectors[2].count = {10, 5, 5};
	known.towns.push_back(town);
	known.samSites.push_back({2, 4});
	return known;
}
constexpr std::int32_t B1 = 1, C1 = 2, B2 = 7; // their places in the box

unsigned Everybody(const Militia& box)
{
	unsigned number = box.onCursor();
	for (std::size_t i = 0; i < 3; ++i) number += box.counts(i)[0] + box.counts(i)[1] + box.counts(i)[2];
	return number;
}

void MilitiaBoxOpens()
{
	Militia box;
	auto known = Drassen();
	CHECK(box.open(known, {9, 9}) == Militia::Opening::None && box.open(known, {2, 4}) == Militia::Opening::SamSite && !box.isOpen(),
		"outside the towns there is no box, and a SAM site says so");
	known.towns[0].sectors[1].training = false;
	CHECK(box.open(known, {3, 1}) == Militia::Opening::NotInThisTown && box.town() == 2 && !box.isOpen(), "nor where no militia may be");
	known.towns[0].fighting = true;
	CHECK(box.open(known, {2, 1}) == Militia::Opening::Fighting && !box.isOpen(), "nor during a fight");
	known.towns[0].fighting = false;
	CHECK(box.open(known, {2, 1}) == Militia::Opening::Opened && box.isOpen() && box.indexAt(B1) == 0 && box.indexAt(C1) == 1 &&
		box.indexAt(B2) == 2 && box.indexAt(0) == -1 && box.indexAt(-1) == -1 && box.indexAt(36) == -1, "the town's sectors lie as on the map");
	box.clickRegion(0);
	CHECK(box.selected() == Militia::NoRegion, "a place outside the town cannot be chosen");
	box.clickRegion(B1);
	CHECK(box.selected() == B1, "one of its sectors can");
	box.clickRegion(B1);
	CHECK(box.selected() == Militia::NoRegion, "and a second click lets it go");
}

void MilitiaBoxMoves()
{
	Militia box;
	const auto known = Drassen();
	(void)box.open(known, {2, 1});
	CHECK(!box.pickUp(0, Militia::Step::One) && !box.changed(), "without a sector nobody is picked up");
	box.clickRegion(B1);
	CHECK(box.pickUp(0, Militia::Step::One) && box.counts(0)[0] == 2 && box.cursor()[0] == 1, "one at a time");
	CHECK(box.pickUp(0, Militia::Step::Five) && box.counts(0)[0] == 0 && box.cursor()[0] == 3 && !box.pickUp(0, Militia::Step::All) &&
		box.buttonEnabled(0), "five at a time as far as there are");
	box.clickRegion(B2);
	CHECK(!box.drop(0, Militia::Step::One) && box.onCursor() == 3, "a full sector takes nobody");
	box.clickRegion(C1);
	CHECK(!box.buttonEnabled(1) && box.drop(0, Militia::Step::All) && box.counts(1)[0] == 3 && !box.onCursor() && Everybody(box) == 26,
		"another does");
	auto order = box.order();
	CHECK(box.changed() && order.town == 2 && !order.disband && order.rows.size() == 2 && order.rows[0].sector == (CoopRouteSector{2, 1}) &&
		order.rows[0].before[0] == 3 && order.rows[0].count[0] == 0 && order.rows[0].count[1] == 2 && order.rows[1].count[0] == 3,
		"the order names the sectors that changed, as they were and as they are");
	CHECK(box.pickUp(0, Militia::Step::Five) && box.order().disband, "who is on the cursor goes home");
	box.putBack();
	CHECK(!box.onCursor() && !box.order().disband && Everybody(box) == 26, "or is put back somewhere");
}

void MilitiaBoxAuto()
{
	Militia box;
	auto known = Drassen();
	(void)box.open(known, {2, 1});
	CHECK(box.mayEvenOut(), "there is somebody to spread");
	box.unassignAll();
	CHECK(box.onCursor() == 26 && Everybody(box) == 26, "all of them on the cursor");
	box.evenOut();
	unsigned least = 99, most = 0;
	for (std::size_t i = 0; i < 3; ++i)
	{
		const unsigned here = box.counts(i)[0] + box.counts(i)[1] + box.counts(i)[2];
		least = here < least ? here : least; most = here > most ? here : most;
	}
	CHECK(!box.onCursor() && Everybody(box) == 26 && least == 8 && most == 10, "everybody the same number everywhere, the rest one by one");

	// Stock loses the share of a sector with enemies in it.
	known.towns[0].sectors[1].peaceful = false;
	(void)box.open(known, {2, 1});
	box.evenOut();
	CHECK(Everybody(box) == 26 && box.counts(1) == (Militia::Counts{0, 0, 0}), "a sector with enemies gets nobody and nobody is lost");
	known.towns[0].sectors[1].peaceful = true;
	known.mostPerSector = 5;
	(void)box.open(known, {2, 1});
	box.evenOut();
	CHECK(Everybody(box) == 26 && box.onCursor() == 11, "who does not fit stays on the cursor");
	for (auto& sector : known.towns[0].sectors) sector.count = {};
	(void)box.open(known, {2, 1});
	CHECK(!box.mayEvenOut(), "an empty town has nobody to spread");
	box.evenOut();
	CHECK(!box.changed(), "and nothing happens");
	// The most the server's rules can say does not turn over in a sector's byte.
	known.mostPerSector = 1000;
	known.towns[0].sectors[0].count = {200, 0, 0}; known.towns[0].sectors[1].count = {200, 0, 0};
	(void)box.open(known, {2, 1});
	box.clickRegion(B1); (void)box.pickUp(0, Militia::Step::All);
	box.clickRegion(C1); (void)box.drop(0, Militia::Step::All);
	CHECK(box.counts(1)[0] == 255 && box.onCursor() == 145 && box.order().rows[1].count[0] == 255, "a sector holds what the order can say");
}

void MilitiaBoxFollowsTheTown()
{
	Militia box;
	auto known = Drassen();
	const auto start = [&] {
		known = Drassen();
		(void)box.open(known, {2, 1});
		box.clickRegion(B1); (void)box.pickUp(0, Militia::Step::All);
		box.clickRegion(C1); (void)box.drop(0, Militia::Step::All);
	};
	CHECK(box.synchronize(known), "without a box nothing is wrong");
	start();
	known.towns[0].sectors[0].count[0] = 4;
	CHECK(box.synchronize(known) && box.counts(0)[0] == 1 && box.counts(1)[0] == 3 && box.order().rows[0].before[0] == 4,
		"a new militiaman joins what the player did");
	start();
	known.towns[0].sectors[0].count[0] = 2;
	CHECK(!box.synchronize(known) && !box.isOpen(), "somebody the player moved is gone: the box closes");
	start();
	known.towns[0].sectors[1].peaceful = false;
	CHECK(!box.synchronize(known), "nobody comes into a sector with enemies");
	start();
	known.towns[0].fighting = true;
	CHECK(!box.synchronize(known), "a fight ends it");
	start();
	CHECK(!box.synchronize(CoopTownsMilitia{}), "so does a town that is not known any more");
}
}

int main()
{
	MoveBoxLines(); MoveBoxChoices(); MoveBoxRefusals(); MoveBoxCars(); MoveBoxFollowsTheSector(); MoveBoxAllOfThisPlayers(); SquadsApart();
	MilitiaBoxOpens(); MilitiaBoxMoves(); MilitiaBoxAuto(); MilitiaBoxFollowsTheTown();
	if (!failures) std::puts("Co-op map route box tests passed");
	return failures ? 1 : 0;
}
