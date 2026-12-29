// What the map's character panel needs without the game: the chapter MapCharacter there and
// back, one order for several mercs, stock's keys, and which lines are news.
#include <Ja2/CoopClientMapCharacter.h>
#include <Ja2/CoopClientMapGroup.h>
#include <Ja2/CoopClientMapKeys.h>
#include <Ja2/CoopClientMapNotes.h>
#include <Ja2/CoopClientMapWays.h>
#include <Multiplayer/CoopMapCharacter.h>

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

namespace
{
int failures = 0;
#define CHECK(condition, message) do { if (!(condition)) { \
	std::printf("FAIL %d: %s\n", __LINE__, message); ++failures; } } while (false)

std::vector<std::uint8_t> Page(const std::vector<CoopMapCharacter>& mercs)
{
	CoopBookWriter page;
	WriteCoopMapCharacters(page, mercs);
	return page.bytes();
}

std::vector<std::uint8_t> Order(const CoopMapGroupOrder& order)
{
	CoopBookWriter bytes;
	WriteCoopMapGroupOrder(bytes, order);
	return bytes.bytes();
}

void ThePage()
{
	CoopMapCharacter merc;
	merc.merc = {3, 101};
	merc.mine = true;
	merc.body = 2;
	merc.vehicle = 4; merc.vehicleType = 33;
	merc.facility = 7;
	merc.trainingStat = 5;
	merc.repair = CoopMapRepair::Vehicle; merc.repairVehicle = 9;
	merc.arrival = 123456;
	merc.salary = {{1000, 6000, 11000}};
	merc.lastContract = 2;
	merc.depositSum = -5;
	merc.deposit = true;
	merc.startDay = 3; merc.unpaidDays = 12;
	CoopMapCharacter other;
	other.merc = {4, 1};
	const auto bytes = Page({merc, other});
	CHECK(bytes.size() == 2 + 2 * CoopMapCharacterRowBytes, "a row has its size");
	std::vector<CoopMapCharacter> read;
	CHECK(ReadCoopMapCharacters(bytes, read) && read.size() == 2, "the page there and back");
	const CoopMapCharacter& back = read.front();
	CHECK(back.merc == merc.merc && back.mine && back.body == 2 && back.vehicle == 4 && back.vehicleType == 33 && back.facility == 7 &&
		back.trainingStat == 5 && back.repair == CoopMapRepair::Vehicle && back.repairVehicle == 9 && back.arrival == 123456, "who and what");
	CHECK(back.salary[0] == 1000 && back.salary[1] == 6000 && back.salary[2] == 11000 && back.lastContract == 2 && back.depositSum == -5 &&
		back.deposit && !back.insured && back.startDay == 3 && back.unpaidDays == 12, "and the money");
	CHECK(!read[1].mine && read[1].facility == -1 && read[1].arrival == 0, "somebody with nothing to say");

	const auto refused = [&](CoopMapCharacter wrong) {
		std::vector<CoopMapCharacter> kept = read;
		return !ReadCoopMapCharacters(Page({wrong}), kept) && kept.size() == 2;
	};
	CoopMapCharacter wrong = merc;
	wrong.merc = {};
	CHECK(refused(wrong), "nobody has no row");
	wrong = merc; wrong.facility = -2;
	CHECK(refused(wrong), "no such facility");
	wrong = merc; wrong.vehicle = 0;
	CHECK(refused(wrong), "a person is no kind of vehicle");
	wrong = merc; wrong.trainingStat = CoopCampaignTrainableStats;
	CHECK(refused(wrong), "no such stat");
	for (std::size_t size = 0; size < bytes.size(); ++size)
		if (std::vector<CoopMapCharacter> kept; ReadCoopMapCharacters({bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)}, kept))
			CHECK(false, "half a page is none");
	auto longer = bytes;
	longer.push_back(0);
	CHECK(!ReadCoopMapCharacters(longer, read), "nor one with something behind it");
}

void TheOrder()
{
	CoopMapGroupOrder order;
	order.first = {1, 11};
	order.others = {{2, 12}, {3, 13}};
	order.kind = 7; order.parameter = 1;
	CoopMapGroupOrder read;
	CHECK(ReadCoopMapGroupOrder(Order(order), read) && read.what == CoopMapGroupWork::Assignment && read.first == order.first &&
		read.others == order.others && read.kind == 7 && read.parameter == 1, "an assignment for three");
	order.others.clear();
	CHECK(ReadCoopMapGroupOrder(Order(order), read) && read.others.empty(), "and for one");

	CoopMapGroupOrder menu;
	menu.what = CoopMapGroupWork::Work;
	menu.first = {1, 11};
	menu.others = {{2, 12}};
	menu.work.merc = {1, 11};
	menu.work.x = 9; menu.work.y = 1; menu.work.work = CoopAssignWork::TrainSelf; menu.work.a = 4; menu.work.agreed = 300;
	const auto bytes = Order(menu);
	CHECK(ReadCoopMapGroupOrder(bytes, read) && read.what == CoopMapGroupWork::Work && read.work.merc == menu.first && read.work.x == 9 &&
		read.work.work == CoopAssignWork::TrainSelf && read.work.a == 4 && read.work.agreed == 300, "a line of the assignment menu");
	for (std::size_t size = 0; size < bytes.size(); ++size)
		CHECK(!ReadCoopMapGroupOrder({bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)}, read), "half an order is none");
	menu.work.merc = {2, 12};
	CHECK(!ReadCoopMapGroupOrder(Order(menu), read), "the line is the clicked merc's");

	CoopMapGroupOrder contract;
	contract.what = CoopMapGroupWork::Contract;
	contract.first = {1, 11};
	contract.others = {{2, 12}};
	contract.kind = 3;
	CHECK(ReadCoopMapGroupOrder(Order(contract), read) && read.what == CoopMapGroupWork::Contract && read.kind == 3, "two weeks for two");
	contract.kind = 4;
	CHECK(!ReadCoopMapGroupOrder(Order(contract), read), "there is no fourth length");
	contract.kind = 0;
	CHECK(!ReadCoopMapGroupOrder(Order(contract), read), "nor none");

	order.kind = 1;
	order.others = {{2, 12}, {2, 12}};
	CHECK(!ReadCoopMapGroupOrder(Order(order), read), "nobody twice");
	order.others = {order.first};
	CHECK(!ReadCoopMapGroupOrder(Order(order), read), "nor the first once more");
	order.others.assign(1, TacticalEntityId{});
	CHECK(!ReadCoopMapGroupOrder(Order(order), read), "nor nobody");
	order.others.clear();
	for (std::uint16_t slot = 2; order.others.size() < MaximumCoopMapGroup; ++slot) order.others.push_back({slot, 1});
	CHECK(ReadCoopMapGroupOrder(Order(order), read) && read.others.size() == MaximumCoopMapGroup, "as many as the list may hold");
	CHECK(Order(order).size() <= MaximumCoopBookOrderBytes, "which one order can carry");

	std::wstring words = JoinCoopMapGroupAnswer(L"Someone cannot.", true);
	CHECK(SplitCoopMapGroupAnswer(words) && words == L"Someone cannot.", "some could not, and why the first said something");
	words = JoinCoopMapGroupAnswer(L"", true);
	CHECK(SplitCoopMapGroupAnswer(words) && words.empty(), "also with nothing else to say");
	words = JoinCoopMapGroupAnswer(L"Fine.", false);
	CHECK(!SplitCoopMapGroupAnswer(words) && words == L"Fine.", "all could");
}

void TheKeys()
{
	using Does = CoopClientMapKey::Does;
	const auto is = [](std::uint32_t key, bool alt, Does does, unsigned which = 0) {
		const CoopClientMapKey found = CoopClientMapKeyOf(key, alt);
		return found.does == does && found.which == which;
	};
	CHECK(is(F1, false, Does::Sort, 0) && is(F6, false, Does::Sort, 5) && is(F1, true, Does::Sort, 0) && is(F7, false, Does::Nothing), "F1 to F6 sort");
	CHECK(is('a', true, Does::Assign) && is('a', false, Does::Nothing), "Alt+A is the assignment menu, A alone the airspace");
	CHECK(is('c', false, Does::Contract), "C is the contract menu");
	CHECK(is(INSERT, false, Does::Up) && is(DEL, false, Does::Down), "Insert and Delete go up and down below the ground");
	CHECK(is('1', false, Does::Squad, 0) && is('9', false, Does::Squad, 8) && is('0', false, Does::Squad, 9), "1 to 0 are the first ten squads");
	CHECK(is('!', false, Does::Squad, 10) && is('(', false, Does::Squad, 18) && is(')', false, Does::Squad, 19), "with Shift the next ten");
	CHECK(is('q', false, Does::Nothing) && is(ESC, false, Does::Nothing) && is(0, false, Does::Nothing), "other keys are somebody else's");
}

void TheNotes()
{
	CoopClientMapNotes notes;
	notes.begin(7, false);
	CHECK(notes.state(100, L"Two contracts have ended."), "something new is told");
	CHECK(notes.hint(L"Right-click the clock."), "and how to do something");
	CHECK(notes.answer(336, 5), "and an answer");
	notes.end();
	notes.begin(7, false);
	CHECK(!notes.state(100, L"Two contracts have ended.") && !notes.hint(L"Right-click the clock.") && !notes.answer(336, 5), "once");
	CHECK(notes.state(120, L"The other player has the time controls."), "another line for itself");
	notes.end();
	notes.begin(7, false);
	CHECK(notes.state(100, L"One contract has ended.") && notes.answer(336, 6), "other words and the next answer are news");
	notes.end();
	notes.begin(7, false);
	notes.end();
	notes.begin(7, false);
	CHECK(notes.state(100, L"One contract has ended.") && !notes.hint(L"Right-click the clock."), "what was over begins anew; a hint does not");
	notes.end();
	notes.begin(7, true);
	CHECK(!notes.answer(336, 9) && !notes.answer(400, 2), "an answer from before the map was read elsewhere");
	notes.end();
	notes.begin(7, false);
	CHECK(!notes.answer(336, 9) && notes.answer(336, 10), "and the next one is news again");
	notes.end();
	notes.begin(8, false);
	CHECK(notes.hint(L"Right-click the clock.") && notes.answer(336, 10), "another campaign starts from nothing");
}
}

// The right button on a destination: the ways of all the selected end, one order each.
void TheWays()
{
	const auto groups = std::make_unique<CoopCampaignGroups>();
	groups->available = true;
	groups->groupCount = 6;
	groups->memberCount = 7;
	const auto squad = [&](std::size_t at, std::uint8_t x, std::uint8_t to, std::uint16_t members) {
		CoopCampaignGroup& group = groups->groups[at];
		group.id = {static_cast<std::uint8_t>(20 + at), 1};
		group.x = x; group.y = 2;
		group.destinationX = to; group.destinationY = to ? 2 : 0;
		group.firstMember = static_cast<std::uint16_t>(at ? groups->groups[at - 1].firstMember + groups->groups[at - 1].memberCount : 0);
		group.memberCount = members;
		for (std::size_t member = 0; member < members; ++member)
			groups->members[group.firstMember + member].actor = {static_cast<std::uint16_t>(group.firstMember + member), 7};
	};
	squad(0, 3, 9, 1);     // the clicked merc's, whose order is gone
	squad(1, 4, 9, 2);
	squad(2, 5, 0, 1);     // goes nowhere
	squad(3, 6, 8, 1);
	squad(4, 7, 8, 1);     // nobody of it is selected
	squad(5, 8, 9, 1);     // the helicopter, which takes no such order
	groups->groups[3].betweenSectors = true;
	groups->groups[3].nextX = 7; groups->groups[3].nextY = 2;
	groups->groups[5].vehicle = true; groups->groups[5].transportationMask = 0x10;
	groups->members[6].assignment = 43;
	CoopClientMapWays ways;
	CoopRouteOrder order;
	CHECK(!ways.waiting() && !ways.next(*groups, order), "nothing to end at first");
	ways.end(*groups, {{0, 7}, {1, 7}, {2, 7}, {3, 7}, {4, 7}, {4, 6}, {6, 7}}, {20, 1});
	CHECK(ways.next(*groups, order) && order.groups.size() == 1 && order.groups.front().slot == 21 && order.from.x == 4 && order.from.y == 2 &&
		!order.onTheRoad && order.stops.empty(), "one order for a squad, however many of it are selected");
	CHECK(ways.next(*groups, order) && order.groups.front().slot == 21, "which is asked for again until it went out");
	ways.sent();
	groups->groups[3].x = 7;
	CHECK(ways.next(*groups, order) && order.groups.front().slot == 23 && order.from.x == 7 && order.onTheRoad,
		"the next one from where its squad is by now, and not the squad that goes nowhere");
	groups->groups[3].destinationX = 0;
	CHECK(!ways.next(*groups, order) && !ways.waiting(), "a squad that has arrived needs no order");
	groups->groups[3].destinationX = 8;
	ways.end(*groups, {{3, 7}, {4, 7}, {6, 7}}, {});
	ways.endFlight({6, 7});
	CHECK(ways.next(*groups, order) && order.groups.front().slot == 23 && !ways.takeFlight().valid(), "the squads' ways end first");
	ways.sent();
	CHECK(!ways.next(*groups, order) && ways.waiting(), "Skyrider's is still to come");
	const TacticalEntityId rider = ways.takeFlight();
	CHECK(rider.slot == 6 && rider.incarnation == 7 && !ways.waiting() && !ways.takeFlight().valid(), "and ends once");
	ways.end(*groups, {{1, 7}}, {});
	ways.endFlight({6, 7});
	ways.clear();
	CHECK(!ways.waiting() && !ways.takeFlight().valid(), "and none goes out without the map");
}

int main()
{
	ThePage();
	TheOrder();
	TheKeys();
	TheNotes();
	TheWays();
	// Black to red and back in steps of 70 ms.
	CHECK(CoopClientMapGlowShade(0) == 0 && CoopClientMapGlowShade(69) == 0 && CoopClientMapGlowShade(700) == 10 &&
		CoopClientMapGlowShade(770) == 9 && CoopClientMapGlowShade(1400) == 0, "the item in the hand glows as in stock");
	CHECK(CoopClientContractRefusal(5) && CoopClientContractRefusal(6) && !CoopClientContractRefusal(1) && !CoopClientContractRefusal(8),
		"the reasons a player can do something about have words");
	std::printf("co-op map character: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
