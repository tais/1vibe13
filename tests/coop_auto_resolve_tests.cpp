#include "CoopAutoResolve.h"
#include "Ja2/CoopClientAutoResolveButtons.h"

#include <cstdio>
#include <memory>
#include <random>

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

using Kind = CoopAutoResolveKind;

CoopAutoResolveFight Fight()
{
	CoopAutoResolveFight fight;
	fight.fight = 0x100000005ull; fight.x = 9; fight.y = 1; fight.encounterCode = 4; fight.retreat = true;
	fight.militiaCount = 60; fight.enemyCount = 3;
	CoopAutoResolveMerc merc;
	merc.slot = 3; merc.incarnation = 88; merc.profile = 40; merc.face = 40; merc.body = 1; merc.voice = 40; merc.mine = true; merc.name = L"Ivan";
	fight.mercs.push_back(merc);
	merc = {};
	merc.slot = 4; merc.incarnation = 90; merc.kind = Kind::Robot; merc.profile = 62; merc.imp = true; merc.voice = 501; merc.name = L"\u0418\u0432\u0430\u043D";
	fight.mercs.push_back(merc);
	for (int i = 0; i < 50; ++i) fight.militia.push_back({Kind::Militia, Kind::Militia, 9, 0, 2});
	fight.enemies = {{Kind::EnemyRobot, Kind::EnemyRobot, 65, 20, 0}, {Kind::Elite, Kind::Troop, 1, 0, 3}, {Kind::Tank, Kind::Tank, 4, 22, 1}};
	return fight;
}

CoopAutoResolveState State()
{
	CoopAutoResolveState state;
	state.fight = 0x100000005ull; state.speed = CoopAutoResolveSpeed::Fast; state.paused = true;
	state.surrenderOffered = state.surrenderAsked = true; state.bandage = CoopAutoResolveBandage::NoKit;
	state.aliveMercs = 2; state.aliveMilitia = 60; state.aliveEnemies = 1; state.elapsedMilliseconds = 61000;
	state.mercs = {{{80, 90, 0, 4}, 6, 95, 70}, {{0, 90, CoopAutoResolveCell::Retreating, 255}, 0, 100, 50}};
	state.militia.resize(50, {60, 65, 0, 0});
	state.enemies = {{100, 100, 0, 0}, {0, 77, 0, 3}, {40, 90, CoopAutoResolveCell::Retreated, 1}};
	return state;
}

template <class Page, class WritePage>
std::vector<std::uint8_t> Bytes(const Page& page, WritePage write)
{
	CoopBookWriter to;
	write(to, page);
	return to.bytes();
}

// Whatever arrives: no crash, no page larger than it may be, and never a page from cut or lengthened bytes.
template <class Page, class ReadPage>
void Hostile(const std::vector<std::uint8_t>& whole, ReadPage read, const char* what)
{
	auto page = std::make_unique<Page>();
	for (std::size_t length = 0; length < whole.size(); ++length)
	{
		const std::vector<std::uint8_t> cut(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(length));
		CoopBookReader from(cut);
		CHECK(!read(from, *page), what);
	}
	std::vector<std::uint8_t> longer = whole;
	longer.push_back(0);
	CoopBookReader after(longer);
	CHECK(!read(after, *page), what);
	std::mt19937 random(7);
	for (int round = 0; round < 4000; ++round)
	{
		std::vector<std::uint8_t> broken = whole;
		for (int change = 0; change <= round % 4; ++change) broken[random() % broken.size()] = static_cast<std::uint8_t>(random());
		CoopBookReader from(broken);
		(void)read(from, *page);
	}
}

void Pages()
{
	const auto fightBytes = Bytes(Fight(), WriteCoopAutoResolveFight);
	CoopAutoResolveFight fight;
	CoopBookReader fromFight(fightBytes);
	CHECK(ReadCoopAutoResolveFight(fromFight, fight) && fight == Fight(), "the fight page comes over whole");
	Hostile<CoopAutoResolveFight>(fightBytes, ReadCoopAutoResolveFight, "a cut fight page is no page");

	const auto stateBytes = Bytes(State(), WriteCoopAutoResolveState);
	CoopAutoResolveState state;
	CoopBookReader fromState(stateBytes);
	CHECK(ReadCoopAutoResolveState(fromState, state) && state == State(), "the state page comes over whole");
	CHECK(CoopAutoResolveStateFits(fight, state), "the state of this fight fits");
	Hostile<CoopAutoResolveState>(stateBytes, ReadCoopAutoResolveState, "a cut state page is no page");
	CoopAutoResolveState other = State();
	other.fight = 9;
	CHECK(!CoopAutoResolveStateFits(fight, other), "the state of another fight does not fit");
	other = State();
	other.enemies.pop_back();
	CHECK(!CoopAutoResolveStateFits(fight, other), "nor one with other cells");

	CoopAutoResolveSounds sounds{5, 12, {{10, CoopAutoResolveSoundKind::Sample, 300, 0, 80}, {12, CoopAutoResolveSoundKind::EnemyVoice, 4, 2, 0}}};
	const auto soundBytes = Bytes(sounds, WriteCoopAutoResolveSounds);
	CoopAutoResolveSounds heard;
	CoopBookReader fromSounds(soundBytes);
	CHECK(ReadCoopAutoResolveSounds(fromSounds, heard) && heard == sounds, "the sounds come over whole");
	Hostile<CoopAutoResolveSounds>(soundBytes, ReadCoopAutoResolveSounds, "a cut sound page is no page");
}

template <class Page, class WritePage, class ReadPage>
bool Refused(const Page& page, WritePage write, ReadPage read)
{
	const auto bytes = Bytes(page, write);
	auto out = std::make_unique<Page>();
	CoopBookReader from(bytes);
	return !read(from, *out);
}

void Rules()
{
	const auto fight = [](auto change) {
		CoopAutoResolveFight page = Fight();
		change(page);
		return Refused(page, WriteCoopAutoResolveFight, ReadCoopAutoResolveFight);
	};
	CHECK(fight([](auto& p) { p.fight = 0; }) && fight([](auto& p) { p.x = 0; }) && fight([](auto& p) { p.y = 17; }), "a fight has a name and a sector");
	CHECK(fight([](auto& p) { p.enemyCount = 2; }) && fight([](auto& p) { p.militiaCount = 49; }), "no more cells than people");
	CHECK(fight([](auto& p) { p.enemies.clear(); p.enemyCount = 0; }) && fight([](auto& p) { p.enemyCount = 300; }), "between one and 255 enemies");
	CHECK(fight([](auto& p) { p.mercs[0].kind = Kind::Elite; }) && fight([](auto& p) { p.enemies[0].cell = Kind::Militia; }) &&
		fight([](auto& p) { p.militia[0].soldier = Kind::Troop; }) && fight([](auto& p) { p.enemies[0].soldier = Kind::Merc; }), "everybody on their own side");
	CHECK(fight([](auto& p) { p.mercs.resize(MaximumCoopAutoResolveMercs + 1); }) &&
		fight([](auto& p) { p.enemyCount = 200; p.enemies.resize(MaximumCoopAutoResolveEnemies + 1, p.enemies[1]); }), "no more than stock draws");

	const auto state = [](auto change) {
		CoopAutoResolveState page = State();
		change(page);
		return Refused(page, WriteCoopAutoResolveState, ReadCoopAutoResolveState);
	};
	CHECK(state([](auto& p) { p.surrenderOffered = false; }), "nobody is asked without an offer");
	CHECK(state([](auto& p) { p.enemies[0].flags = 8; }) && state([](auto& p) { p.status = static_cast<CoopAutoResolveStatus>(6); }) &&
		state([](auto& p) { p.speed = static_cast<CoopAutoResolveSpeed>(3); }), "unknown marks are refused");

	const auto sounds = [](std::uint32_t newest, std::uint32_t first, std::uint32_t second) {
		return Refused(CoopAutoResolveSounds{5, newest, {{first, CoopAutoResolveSoundKind::Sample, 1, 0, 1}, {second, CoopAutoResolveSoundKind::Sample, 1, 0, 1}}},
			WriteCoopAutoResolveSounds, ReadCoopAutoResolveSounds);
	};
	CHECK(!sounds(4, 3, 4) && sounds(4, 4, 4) && sounds(4, 4, 3) && sounds(5, 3, 4) && sounds(3, 3, 4), "sounds have rising numbers up to the newest");

	// The largest window there can be fits in one page.
	CoopAutoResolveFight largest = Fight();
	largest.mercs.resize(MaximumCoopAutoResolveMercs, largest.mercs[1]);
	for (auto& merc : largest.mercs) merc.name = L"\u4E00\u4E00\u4E00\u4E00\u4E00\u4E00\u4E00\u4E00\u4E00\u4E00";
	largest.enemyCount = 255;
	largest.enemies.resize(MaximumCoopAutoResolveEnemies, largest.enemies[1]);
	CHECK(Bytes(largest, WriteCoopAutoResolveFight).size() < 16384, "the largest fight fits in a page");
}

void Requests()
{
	for (std::uint8_t number = 0; number <= static_cast<std::uint8_t>(CoopAutoResolveOrder::Last); ++number)
	{
		const auto order = static_cast<CoopAutoResolveOrder>(number);
		CoopAutoResolveRequest request;
		request.fight = 12;
		if (order == CoopAutoResolveOrder::RetreatMerc) { request.slot = 5; request.incarnation = 77; }
		if (order == CoopAutoResolveOrder::Surrender) request.yes = true;
		CoopBookWriter to;
		WriteCoopAutoResolveRequest(to, order, request);
		CoopBookReader from(to.bytes());
		CoopAutoResolveRequest out;
		CHECK(ReadCoopAutoResolveRequest(from, order, out) && out == request, "an order comes over whole");
		std::vector<std::uint8_t> longer = to.bytes();
		longer.push_back(1);
		CoopBookReader after(longer);
		CHECK(!ReadCoopAutoResolveRequest(after, order, out), "an order has nothing behind it");
		CHECK(CoopAutoResolveOrderKind(order) == CoopBookOrderKind(CoopBookChapter::AutoResolve, number), "each click has its own kind");
	}
	CoopBookWriter to;
	WriteCoopAutoResolveRequest(to, CoopAutoResolveOrder::Done, {});
	CoopBookReader from(to.bytes());
	CoopAutoResolveRequest out;
	CHECK(!ReadCoopAutoResolveRequest(from, CoopAutoResolveOrder::Done, out), "an order names its battle");
}

// Every sound once, and nothing from before this player was there.
void Sounds()
{
	CoopAutoResolveSoundReader reader;
	CoopAutoResolveSounds page{5, 2, {{1, CoopAutoResolveSoundKind::Sample, 10, 0, 1}, {2, CoopAutoResolveSoundKind::Sample, 11, 0, 1}}};
	CHECK(reader.take(&page).empty(), "a player who comes in late hears no old shots");
	CHECK(reader.take(&page).empty(), "the same page again is silent");
	page.sounds.push_back({3, CoopAutoResolveSoundKind::Sample, 12, 0, 1});
	page.newest = 3;
	auto now = reader.take(&page);
	CHECK(now.size() == 1 && now[0].sound == 12, "a new shot is heard");
	CHECK(reader.take(&page).empty(), "once");
	// The oldest have left the page before this player saw them.
	page = {5, 9, {{8, CoopAutoResolveSoundKind::Sample, 13, 0, 1}, {9, CoopAutoResolveSoundKind::Sample, 14, 0, 1}}};
	now = reader.take(&page);
	CHECK(now.size() == 2 && now[0].number == 8 && now[1].number == 9, "what the page still has is heard in order");
	page = {6, 4, {{4, CoopAutoResolveSoundKind::Sample, 15, 0, 1}}};
	CHECK(reader.take(&page).empty(), "another battle starts at its newest");
	(void)reader.take(nullptr);
	CHECK(reader.take(&page).empty(), "and so does the same one after a lost connection");
}

void Window()
{
	using namespace CoopClientAutoResolve;
	const auto at = [](const ButtonStates& states, Button button) { return states[static_cast<std::size_t>(button)]; };
	const auto count = [](const ButtonStates& states) { int shown = 0; for (const auto& state : states) shown += state.shown; return shown; };
	CoopAutoResolveFight fight = Fight();
	CoopAutoResolveState state = State();
	state.surrenderOffered = state.surrenderAsked = state.paused = false;
	ButtonStates states = ButtonsOf(fight, state);
	CHECK(count(states) == 5 && at(states, Button::Fast).down && !at(states, Button::Play).down && !at(states, Button::Pause).down &&
		at(states, Button::Retreat).enabled, "a fight has its speeds, pause and retreat, and the speed it goes at is down");
	state.paused = true;
	fight.retreat = false;
	states = ButtonsOf(fight, state);
	CHECK(at(states, Button::Pause).down && !at(states, Button::Fast).down && !at(states, Button::Retreat).enabled && at(states, Button::Retreat).shown,
		"paused, only that button is down; retreat only where stock allows it");
	state.surrenderOffered = true;
	CHECK(count(ButtonsOf(fight, state)) == 0, "while the other player answers there is nothing to press");
	state.surrenderAsked = true;
	states = ButtonsOf(fight, state);
	CHECK(count(states) == 2 && at(states, Button::Yes).enabled && at(states, Button::No).enabled, "the offer is answered yes or no");
	state.surrenderOffered = state.surrenderAsked = false;
	state.status = CoopAutoResolveStatus::Victory;
	state.bandage = CoopAutoResolveBandage::NoKit;
	states = ButtonsOf(fight, state);
	CHECK(count(states) == 2 && at(states, Button::DoneWin).enabled && at(states, Button::Bandage).shown && !at(states, Button::Bandage).enabled,
		"a victory has Done and the bandages");
	state.bandage = CoopAutoResolveBandage::Allowed;
	CHECK(at(ButtonsOf(fight, state), Button::Bandage).enabled, "which work when somebody can bandage");
	state.aliveMercs = 0;
	CHECK(count(ButtonsOf(fight, state)) == 1 && at(ButtonsOf(fight, state), Button::DoneLose).shown, "the militia's own victory has only Done");
	state.aliveMercs = 2;
	state.status = CoopAutoResolveStatus::Defeat;
	CHECK(count(ButtonsOf(fight, state)) == 1 && at(ButtonsOf(fight, state), Button::DoneLose).shown, "and so has every other end");
	CHECK(OrderOf(Button::No) == CoopAutoResolveOrder::Surrender && OrderOf(Button::DoneWin) == CoopAutoResolveOrder::Done &&
		OrderOf(Button::DoneLose) == CoopAutoResolveOrder::Done && OrderOf(Button::Retreat) == CoopAutoResolveOrder::RetreatAll, "each button has its order");

	CHECK(OpeningPercentage(0) == 0 && OpeningPercentage(OpeningMilliseconds) == 100 && OpeningPercentage(~0ull) == 100, "the window opens from nothing to all of it");
	for (std::uint64_t time = 1; time <= OpeningMilliseconds; ++time)
		CHECK(OpeningPercentage(time) >= OpeningPercentage(time - 1) && OpeningPercentage(time) <= 100, "and only grows");
}
}

int main()
{
	Pages();
	Rules();
	Requests();
	Sounds();
	Window();
	if (failures) std::printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
