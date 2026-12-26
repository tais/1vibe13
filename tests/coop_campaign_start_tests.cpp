// The start of a co-op campaign: who is ready to land and when the helicopter leaves,
// what the map's time controls and boxes do before that, and the features' switches.
#include <Ja2/CampaignFeatureNames.h>
#include <Ja2/FullEngineCoopClientMapStart.h>
#include <Multiplayer/CoopCampaignStart.h>

#include <cstdio>
#include <set>
#include <string>
#include <string_view>
#include <vector>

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

PeerIdentity Player(std::uint8_t number)
{
	PeerIdentity player{};
	player[0] = number;
	return player;
}
const PeerIdentity Ann = Player(1), Bob = Player(2);

CoopCampaignStartPage Page(std::uint16_t hired, bool ready, std::uint8_t others, std::uint8_t othersReady)
{
	CoopCampaignStartPage page;
	page.hired = hired;
	page.ready = ready;
	page.others = others;
	page.othersReady = othersReady;
	return page;
}

bool Travels(const CoopCampaignStartPage& page)
{
	CoopBookWriter write;
	CoopCampaignStartPage back;
	return WriteCoopCampaignStartPage(page, write) && write.bytes().size() == CoopCampaignStartPageWireSize &&
		ReadCoopCampaignStartPage(write.bytes(), back) && back == page;
}

void PageBytes()
{
	CHECK(Travels(Page(0, false, 0, 0)) && Travels(Page(0, false, 1, 0)) && Travels(Page(3, false, 1, 1)) &&
		Travels(Page(18, true, 1, 0)) && Travels(Page(0xFFFF, true, 2, 2)), "every state arrives as it was sent");
	CoopBookWriter refused;
	CHECK(!WriteCoopCampaignStartPage(Page(0, true, 1, 0), refused) && !WriteCoopCampaignStartPage(Page(0, false, 1, 1), refused) &&
		refused.bytes().empty(), "nobody can be ready with nobody hired");
	CHECK(!WriteCoopCampaignStartPage(Page(1, true, 1, 2), refused) &&
		!WriteCoopCampaignStartPage(Page(1, true, static_cast<std::uint8_t>(MaximumAuthorityPeers), 0), refused), "no more players than there can be");

	CoopBookWriter write;
	CHECK(WriteCoopCampaignStartPage(Page(3, true, 1, 0), write), "a page to break");
	const std::vector<std::uint8_t> good = write.bytes();
	CoopCampaignStartPage kept = Page(7, true, 1, 1);
	for (std::size_t length = 0; length < good.size(); ++length)
		CHECK(!ReadCoopCampaignStartPage({good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length)}, kept), "a cut page is refused");
	auto longer = good;
	longer.push_back(0);
	auto flag = good, others = good, nobody = good;
	flag[2] = 2;
	others[4] = 9;
	nobody[0] = nobody[1] = 0;
	CHECK(!ReadCoopCampaignStartPage(longer, kept) && !ReadCoopCampaignStartPage(flag, kept) &&
		!ReadCoopCampaignStartPage(others, kept) && !ReadCoopCampaignStartPage(nobody, kept), "a page that cannot be is refused");
	CHECK(kept == Page(7, true, 1, 1), "a refused page changes nothing");
}

void OrderBytes()
{
	for (const bool wanted : {false, true})
	{
		CoopBookWriter order;
		order.flag(wanted);
		bool ready = !wanted;
		CHECK(ReadCoopCampaignStartReady(order.bytes(), ready) && ready == wanted, "the order arrives as it was sent");
	}
	bool ready = true;
	CHECK(!ReadCoopCampaignStartReady({}, ready) && !ReadCoopCampaignStartReady({2}, ready) &&
		!ReadCoopCampaignStartReady({0, 0}, ready) && ready, "broken bytes are no order");
}

void Settings()
{
	const std::vector<std::wstring> lines{L"Difficulty Level: Expert", L"", L"Squad Size: 8"};
	CoopBookWriter write;
	std::vector<std::wstring> back;
	CHECK(WriteCoopCampaignSettings(lines, write) && ReadCoopCampaignSettings(write.bytes(), back) &&
		back == std::vector<std::wstring>{L"Difficulty Level: Expert", L"Squad Size: 8"}, "the lines arrive, without the empty ones");

	CoopBookWriter many;
	CHECK(WriteCoopCampaignSettings(std::vector<std::wstring>(50, std::wstring(400, L'x')), many) &&
		ReadCoopCampaignSettings(many.bytes(), back) && back.size() == MaximumCoopCampaignSettingsLines &&
		back.front().size() == MaximumCoopCampaignSettingsLine && many.bytes().size() < MaximumCoopBookPageBytes,
		"the longest settings still make one page the client takes");

	CoopBookWriter none;
	CHECK(!WriteCoopCampaignSettings({}, none) && !WriteCoopCampaignSettings({L""}, none) && none.bytes().empty(),
		"no settings, no page");
	const std::vector<std::uint8_t> good = write.bytes();
	back = {L"kept"};
	for (std::size_t length = 0; length < good.size(); ++length)
		CHECK(!ReadCoopCampaignSettings({good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length)}, back), "cut settings are refused");
	auto longer = good;
	longer.push_back(1);
	CHECK(!ReadCoopCampaignSettings(longer, back) && !ReadCoopCampaignSettings({0xFF, 0xFF}, back) &&
		!ReadCoopCampaignSettings({0, 0}, back) && !ReadCoopCampaignSettings({1, 0, 0, 0}, back) &&
		back == std::vector<std::wstring>{L"kept"}, "broken settings are refused and change nothing");
}

void TwoPlayersLandTogether()
{
	CoopCampaignStartReadiness start;
	start.observe({Ann, Bob}, 0, 1000);
	CHECK(!start.say(Ann, true) && !start.landing() && !start.anybodyHired(), "with nobody hired there is no landing to be ready for");
	CHECK(start.say(Ann, false), "and saying so again does no harm");
	start.observe({Ann, Bob}, 2, 1100);
	CHECK(!start.landing() && start.anybodyHired(), "a hire alone starts nothing");
	CHECK(start.say(Ann, true) && start.ready(Ann) && !start.landing(), "one of two waits for the other");
	CHECK(start.page(Ann) == Page(2, true, 1, 0) && start.page(Bob) == Page(2, false, 1, 1), "each player sees both");
	CHECK(start.say(Ann, false) && start.say(Bob, true) && !start.landing(), "who takes it back is waited for");
	CHECK(start.say(Ann, true) && start.landing(), "both ready: the helicopter leaves");
	CHECK(!start.say(Player(9), true) && !start.say(PeerIdentity{}, true), "nobody else has a say");
	start.observe({Ann, Bob}, 0, 1200);
	CHECK(!start.landing() && !start.ready(Ann) && start.page(Bob) == Page(0, false, 1, 0),
		"when the last merc is gone nobody is ready any more");
	start.observe({Ann, Bob}, 1, 1300);
	CHECK(!start.landing(), "and a new hire does not bring the old word back");
}

void OnePlayerGoesAlone()
{
	CoopCampaignStartReadiness start;
	start.observe({Ann}, 1, 1000);
	CHECK(!start.landing() && start.page(Ann) == Page(1, false, 0, 0) && start.say(Ann, true) && start.landing(),
		"one player alone just goes");
	start.observe({Ann, Bob}, 1, 1100);
	CHECK(!start.landing(), "somebody who has just come in is waited for");
	CHECK(start.say(Bob, true) && start.landing(), "until they are ready too");
	start.clear();
	CHECK(!start.landing() && !start.say(Ann, true), "nothing is left over after the start");
	start.observe({}, 3, 1200);
	CHECK(!start.landing(), "nobody here, no landing");
	start.observe({PeerIdentity{}}, 3, 1300);
	CHECK(!start.landing(), "an empty seat is nobody");
}

void ABrokenLine()
{
	constexpr auto gone = CoopCampaignStartReadiness::GoneAfterMilliseconds;
	CoopCampaignStartReadiness start;
	start.observe({Ann, Bob}, 2, 1000);
	CHECK(start.say(Ann, true), "one is ready");
	start.observe({Ann}, 2, 1000 + gone - 1);
	CHECK(!start.landing() && start.page(Ann) == Page(2, true, 1, 0), "a line that has just broken is still waited for");
	start.observe({Ann, Bob}, 2, 1000 + gone);
	start.observe({Ann}, 2, 1000 + 2 * gone - 1);
	CHECK(!start.landing(), "coming back counts from the start again");
	start.observe({Ann}, 2, 1000 + 2 * gone);
	CHECK(start.landing() && start.page(Ann) == Page(2, true, 0, 0), "whoever is really gone is not");

	CoopCampaignStartReadiness both;
	both.observe({Ann, Bob}, 2, 0);
	CHECK(both.say(Ann, true) && both.say(Bob, true), "both are ready");
	both.observe({}, 2, 10);
	CHECK(!both.landing(), "nobody lands an empty table");
	both.observe({Bob}, 2, 20);
	CHECK(both.landing(), "a short break does not undo a player's word");
}

using Start = FullEngineCoopClientMapStart;
using Control = Start::Control;
using Box = Start::Box;
using Line = Start::Line;

void ControlsBeforeTheLanding()
{
	Start map;
	map.synchronize(nullptr, true);
	CHECK(!map.takes(Control::Faster) && !map.press(Control::Faster, true) && !map.wantsLaptop() && !map.fasterEnabled(),
		"later in the campaign the controls are the clock's");
	auto page = Page(0, false, 0, 0);
	map.synchronize(&page, true);
	CHECK(map.takes(Control::Faster) && map.takes(Control::Slower) && map.takes(Control::Toggle) &&
		!map.takes(Control::Pause), "before the landing they are the landing's, and only the pause is the clock's");
	CHECK(!map.fasterEnabled() && !map.slowerEnabled() && !map.press(Control::Slower, true) && map.box() == Box::None,
		"with nobody hired there is nothing to start or stop");
	CHECK(!map.press(Control::Toggle, false) && map.box() == Box::None, "nothing works behind another box");
	CHECK(!map.press(Control::Toggle, true) && map.box() == Box::NobodyHired, "stock's box says to hire first");
	map.synchronize(&page, true);
	CHECK(map.box() == Box::NobodyHired && !map.answer(true) && map.box() == Box::None, "its OK only closes it");
	page.hired = 1;
	CHECK(!map.press(Control::Toggle, true), "the box again");
	map.synchronize(&page, true);
	CHECK(map.box() == Box::None && map.fasterEnabled() && !map.slowerEnabled(), "a hire closes the box and lights the arrow");
	for (const Control control : {Control::Faster, Control::Toggle})
	{
		const auto ready = map.press(control, true);
		CHECK(ready && *ready, "letting time run means ready to land");
	}
	map.synchronize(nullptr, true);
	CHECK(!map.choosing() && !map.takes(Control::Toggle), "after the landing the clock has them back");
}

void WaitingForTheTeammate()
{
	Start map;
	auto page = Page(2, false, 1, 0);
	map.synchronize(&page, true);
	CHECK(map.takeLine() == Line::None, "nothing to say yet");
	page.ready = true;
	map.synchronize(&page, true);
	CHECK(map.takeLine() == Line::Waiting && map.takeLine() == Line::None, "one line says that the other is waited for");
	map.synchronize(&page, true);
	CHECK(map.takeLine() == Line::None && !map.fasterEnabled() && map.slowerEnabled(), "and only one");
	CHECK(!map.press(Control::Faster, true) && map.takeLine() == Line::Waiting, "faster again tells why nothing moves");
	const auto space = map.press(Control::Toggle, true), slower = map.press(Control::Slower, true);
	CHECK(space && !*space && slower && !*slower, "Space and the slower arrow take it back");
	page.ready = false;
	map.synchronize(&page, true);
	CHECK(map.takeLine() == Line::TakenBack, "which is said too, also when a hire took it back");
	page = Page(2, true, 0, 0);
	map.synchronize(&page, true);
	CHECK(!map.press(Control::Faster, true) && map.takeLine() == Line::None, "alone there is nobody to wait for");
}

void TheTeammateAsks()
{
	Start map;
	auto page = Page(2, false, 1, 0);
	map.synchronize(&page, true);
	page.othersReady = 1;
	map.synchronize(&page, false);
	CHECK(map.box() == Box::None, "not while something else is open");
	map.synchronize(&page, true);
	CHECK(map.box() == Box::TeammateReady, "but as soon as it can be seen");
	map.synchronize(&page, false);
	CHECK(map.box() == Box::None, "another box puts it away");
	map.synchronize(&page, true);
	const auto yes = map.answer(true);
	CHECK(yes && *yes && map.box() == Box::None, "YES is ready to land");
	Start other;
	other.synchronize(&page, true);
	CHECK(other.box() == Box::TeammateReady && !other.answer(false), "NO says nothing to the server");
	other.synchronize(&page, true);
	CHECK(other.box() == Box::None, "and is not asked again and again");
	page.othersReady = 0;
	other.synchronize(&page, true);
	page.othersReady = 1;
	other.synchronize(&page, true);
	CHECK(other.box() == Box::TeammateReady, "only when the teammate says it anew");
	page.othersReady = 0;
	other.synchronize(&page, true);
	CHECK(other.box() == Box::None, "a teammate who takes it back takes the question back");
	page = Page(0, false, 1, 0);
	other.synchronize(&page, true);
	other.nobodyHired(true);
	CHECK(other.box() == Box::NobodyHired, "the server's own refusal shows stock's box");
}

void TheLaptopOpensOnce()
{
	Start map;
	auto page = Page(0, false, 1, 0);
	map.synchronize(&page, true);
	CHECK(map.wantsLaptop(), "a campaign begins at the laptop");
	map.laptopOpened();
	CHECK(!map.wantsLaptop(), "once");
	Start later;
	page.hired = 1;
	later.synchronize(&page, true);
	CHECK(!later.wantsLaptop(), "whoever comes back to a hired team finds the map");
}

void Features()
{
	using F = CampaignFeature;
	const auto on = [](std::uint64_t set, F feature) { return (set & CampaignFeatureBit(feature)) != 0; };
	const std::set<std::string_view> names(CampaignFeatureNames.begin(), CampaignFeatureNames.end());
	CHECK(names.size() == CampaignFeatureCount && names.count(std::string_view{}) == 0, "every feature has a name of its own");
	// Saves keep these numbers.
	CHECK(static_cast<unsigned>(F::NewChanceToHit) == 0 && static_cast<unsigned>(F::Food) == 17 &&
		static_cast<unsigned>(F::Disease) == 18 && static_cast<unsigned>(F::Zombies) == 24 &&
		static_cast<unsigned>(F::TransportGroups) == 41, "no feature may ever change its number");
	CHECK(CampaignFeatureNames[17] == "food" && CampaignFeatureNames[24] == "zombies" &&
		CampaignFeatureNames[41] == "transport-groups", "and the names stand at the same numbers");

	std::uint64_t set = SwitchCampaignFeature(0, F::DropAll, true);
	set = SwitchCampaignFeature(set, F::DropAllDamaged, true);
	CHECK(on(set, F::DropAllDamaged) && !on(set, F::DropAll), "the other half of a pair goes off");
	set = SwitchCampaignFeature(SwitchCampaignFeature(0, F::AggressiveAi2, true), F::AggressiveAi, true);
	CHECK(on(set, F::AggressiveAi) && !on(set, F::AggressiveAi2), "the same for the strategic plans");
	set = SwitchCampaignFeature(SwitchCampaignFeature(0, F::MilitiaSectorEquipment, true), F::MilitiaResources, true);
	CHECK(on(set, F::MilitiaResources) && !on(set, F::MilitiaSectorEquipment), "and for the militia's equipment");
	set = SwitchCampaignFeature(0, F::EnemyMedics, true);
	CHECK(on(set, F::EnemyMedics) && on(set, F::EnemyRoles), "a part brings its whole along");
	set = SwitchCampaignFeature(set, F::EnemyRoles, false);
	CHECK(!on(set, F::EnemyMedics) && !on(set, F::EnemyRoles), "a whole takes its parts away");
}
}

int main()
{
	PageBytes();
	OrderBytes();
	Settings();
	TwoPlayersLandTogether();
	OnePlayerGoesAlone();
	ABrokenLine();
	ControlsBeforeTheLanding();
	WaitingForTheTeammate();
	TheTeammateAsks();
	TheLaptopOpensOnce();
	Features();
	if (failures) return 1;
	std::printf("coop campaign start tests passed\n");
	return 0;
}
