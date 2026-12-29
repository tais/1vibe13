#include "CoopWorldUse.h"
#include "CoopTacticalPreview.h"

#include "Ja2/CoopClientBattleCursor.h"
#include "Ja2/CoopClientTacticalKeys.h"
#include "Ja2/CoopClientWorldUsePolicy.h"

#include <cstdio>
#include <utility>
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

using Bytes = std::vector<std::uint8_t>;
constexpr TacticalEntityId Ivan{3, 11}, Fox{4, 12}, Guard{60, 7};

template <class Value>
Bytes Written(void (*write)(CoopBookWriter&, const Value&), const Value& value)
{
	CoopBookWriter to;
	write(to, value);
	return to.bytes();
}

// Every shorter message and one with a byte more is none.
template <class Read>
void Broken(const Bytes& bytes, Read read, const char* what)
{
	bool refused = true;
	for (std::size_t size = 0; size < bytes.size(); ++size)
		refused = refused && !read(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)));
	Bytes longer = bytes;
	longer.push_back(0);
	CHECK(refused && !read(longer), what);
}

void Pages()
{
	CoopUsePlaces places, back;
	places.places = {{100, 1}, {250, 4}, {251, 6}};
	places.mercs = {{Ivan, 0x01, true}, {Fox, 0x2A, false}};
	const Bytes bytes = Written<CoopUsePlaces>(&WriteCoopUsePlaces, places);
	CHECK(ReadCoopUsePlaces(bytes, back) && back.places == places.places && back.mercs.size() == 2, "the places come back");
	CHECK(back.actionAt(250) == 4 && back.actionAt(249) == 0 && back.actionAt(-1) == 0, "each on its own tile");
	CHECK(back.knows(Ivan, 1) && !back.knows(Ivan, 2) && back.knows(Fox, 6) && !back.knows(Fox, 7) && !back.knows(Fox, 0) &&
		!back.knows(Guard, 1), "and who knows how to use them");
	CHECK(back.disguised(Ivan) && !back.disguised(Fox) && !back.disguised(Guard), "and who is disguised");
	Broken(bytes, [](const Bytes& cut) { CoopUsePlaces out; return ReadCoopUsePlaces(cut, out); }, "a cut page is none");
	std::swap(places.places[0], places.places[1]);
	CHECK(!ReadCoopUsePlaces(Written<CoopUsePlaces>(&WriteCoopUsePlaces, places), back), "the tiles rise");
	places.places = {{100, 7}};
	CHECK(!ReadCoopUsePlaces(Written<CoopUsePlaces>(&WriteCoopUsePlaces, places), back), "nobody knows a seventh kind");

	CoopUseQuestions asked, again;
	asked.steals.push_back({5, Ivan, Guard, {{0, 12, 1, 80, 0}, {9, 400, 1, 100, 1500}}});
	asked.parleys.push_back({6, CoopParley::Surrender, Fox, Guard, CoopParleyDemand | CoopParleyRecruit});
	asked.parleys.push_back({7, CoopParley::AbandonFight, Ivan, Guard, 0});
	const Bytes questions = Written<CoopUseQuestions>(&WriteCoopUseQuestions, asked);
	CHECK(ReadCoopUseQuestions(questions, again) && again.steals.size() == 1 && again.steals[0].number == 5 &&
		again.steals[0].thief == Ivan && again.steals[0].victim == Guard && again.steals[0].items.size() == 2 &&
		again.steals[0].items[1].slot == 9 && again.steals[0].items[1].money == 1500, "what the thief found comes back");
	CHECK(again.parleys.size() == 2 && again.parleys[0].buttons == (CoopParleyDemand | CoopParleyRecruit) &&
		again.parleys[1].about == CoopParley::AbandonFight, "and what is asked");
	Broken(questions, [](const Bytes& cut) { CoopUseQuestions out; return ReadCoopUseQuestions(cut, out); }, "cut questions are none");
	asked.steals[0].items.clear();
	CHECK(!ReadCoopUseQuestions(Written<CoopUseQuestions>(&WriteCoopUseQuestions, asked), again), "nobody is asked about empty pockets");

	const std::vector<CoopXRayPerson> people{{77, 1, false, true}, {90, 4, true, false}};
	std::vector<CoopXRayPerson> seen;
	const Bytes rays = Written<std::vector<CoopXRayPerson>>(&WriteCoopXRay, people);
	CHECK(ReadCoopXRay(rays, seen) && seen.size() == 2 && seen[0].helpless && seen[1].hostile && seen[1].tile == 90, "the X-ray's people come back");
	Broken(rays, [](const Bytes& cut) { std::vector<CoopXRayPerson> out; return ReadCoopXRay(cut, out); }, "a cut X-ray is none");
}

void Orders()
{
	const auto tile = [](const CoopUseTile& order) {
		CoopUseTile out;
		return ReadCoopUseTile(Written<CoopUseTile>(&WriteCoopUseTile, order), out) && out.merc == order.merc && out.tile == order.tile &&
			out.level == order.level && out.held == order.held;
	};
	CHECK(tile({Ivan, 500, 1, true}) && tile({Ivan, 0, 0, false}), "a tile comes back");
	CHECK(!tile({Ivan, -1, 0, false}) && !tile({{}, 5, 0, false}) && !tile({Ivan, 5, 2, false}), "nowhere, nobody and no third level");
	Broken(Written<CoopUseTile>(&WriteCoopUseTile, {Ivan, 500, 1, true}),
		[](const Bytes& cut) { CoopUseTile out; return ReadCoopUseTile(cut, out); }, "a cut tile is none");

	const auto person = [](const CoopUsePerson& order) {
		CoopUsePerson out;
		return ReadCoopUsePerson(Written<CoopUsePerson>(&WriteCoopUsePerson, order), out) && out.person == order.person && out.choice == order.choice;
	};
	CHECK(person({Ivan, Guard, 0}) && person({Ivan, Fox, CoopSurgeryNo}), "a person comes back");
	CHECK(!person({Ivan, Ivan, 0}) && !person({Ivan, {}, 0}) && !person({Ivan, Fox, 4}), "not oneself, not nobody, no fourth choice");

	const auto take = [](const CoopTakeStolen& order) {
		CoopTakeStolen out;
		return ReadCoopTakeStolen(Written<CoopTakeStolen>(&WriteCoopTakeStolen, order), out) && out.number == order.number && out.slots == order.slots;
	};
	CHECK(take({Ivan, 5, {0, 9}}) && take({Ivan, 5, {}}), "the chosen pockets, or none");
	CHECK(!take({Ivan, 0, {0}}) && !take({Ivan, 5, {3, 3}}), "a list has a number, a pocket is named once");

	const auto parley = [](const CoopParleyAnswer& order) {
		CoopParleyAnswer out;
		return ReadCoopParleyAnswer(Written<CoopParleyAnswer>(&WriteCoopParleyAnswer, order), out) && out.button == order.button;
	};
	CHECK(parley({Ivan, 6, 0}) && parley({Ivan, 6, 4}) && !parley({Ivan, 6, 5}) && !parley({Ivan, 0, 1}), "four buttons, or the box was closed");

	CoopUseRange range;
	CHECK(ReadCoopUseRange(Written<CoopUseRange>(&WriteCoopUseRange, {{Ivan, 40, 1, false}, {}}), range) && range.place.tile == 40 &&
		range.place.level == 1 && !range.person.valid(), "the range to an empty tile");
	CHECK(ReadCoopUseRange(Written<CoopUseRange>(&WriteCoopUseRange, {{Ivan, 40, 0, false}, Guard}), range) && range.person == Guard, "and to somebody");

	const std::uint32_t surgery = PackCoopSurgery(CoopSurgeryQuestion::WithBlood, true, 12, 30);
	CHECK(CoopSurgeryQuestionOf(surgery) == CoopSurgeryQuestion::WithBlood && CoopSurgeryBleeds(surgery) && CoopSurgeryHeals(surgery) == 12 &&
		CoopSurgeryHealsWithBlood(surgery) == 30, "the surgery's numbers come back");
	CHECK(CoopSurgeryQuestionOf(0) == CoopSurgeryQuestion::None, "no question at all");

	for (std::uint8_t ask = 1; ask <= 14; ++ask) CHECK(ValidCoopPointerAsk(ask), "every ask of the mouse is known");
	CHECK(!ValidCoopPointerAsk(0) && !ValidCoopPointerAsk(15), "and no other");
	CHECK(CoopMoveGait(5 | CoopMoveBackwards) == 5 && CoopMoveGait(8) == 8 && (5 | CoopMoveBackwards) <= MaximumCoopTacticalPreviewAim,
		"a walk backwards keeps its gait");
}

void Cursors()
{
	using Cursor = FullEngineCoopClientCursor;
	CoopClientBattleCursorInput input;
	input.choice = Cursor::Place;
	input.place = 1;
	CHECK(ChooseCoopClientBattleCursor(input) == HACK_RED_UICURSOR, "a computer nobody here can use");
	input.placeKnown = true;
	CHECK(ChooseCoopClientBattleCursor(input) == HACK_GREY_UICURSOR, "and one the merc can");
	input.place = 3;
	CHECK(ChooseCoopClientBattleCursor(input) == WATERTAP_GREY_UICURSOR, "a tap has its own picture");
	input.place = 6;
	CHECK(ChooseCoopClientBattleCursor(input) == GEARWHEEL_GREY_UICURSOR, "and so has a machine");
	input.place = 7;
	CHECK(ChooseCoopClientBattleCursor(input) == INVALID_ACTION_UICURSOR, "nothing else can be used");
	input.choice = Cursor::Jump;
	CHECK(ChooseCoopClientBattleCursor(input) == JUMP_OVER_UICURSOR, "stock's jump");
	input.choice = Cursor::NoUse;
	CHECK(ChooseCoopClientBattleCursor(input) == INVALID_ACTION_UICURSOR, "an item without a use");
	input.choice = Cursor::Exchange;
	CHECK(ChooseCoopClientBattleCursor(input) == EXCHANGE_PLACES_UICURSOR, "changing places");
}

TacticalActorSnapshot Actor(const TacticalEntityId& id, std::uint8_t team, std::int32_t grid, TacticalStance stance)
{
	TacticalActorSnapshot actor;
	actor.id = id;
	actor.team = team;
	actor.grid = grid;
	actor.direction = 4;
	actor.stance = stance;
	actor.life = actor.maximumLife = 80;
	actor.breath = actor.maximumBreath = 100;
	actor.active = actor.inSector = true;
	actor.presentation.flags = TacticalActorRenderPosePresent;
	actor.presentation.animationDirection = actor.direction;
	actor.presentation.worldXQ8 = (grid % 20) * TacticalWorldCellSize * TacticalWorldCoordinateScale;
	actor.presentation.worldYQ8 = (grid / 20) * TacticalWorldCellSize * TacticalWorldCoordinateScale;
	actor.presentation.animationSurface = 1;
	return actor;
}

// What the mouse may mean before the server is asked.
void Mouse()
{
	// The merc in the middle, somebody lying east, somebody standing south.
	const TacticalActorSnapshot merc = Actor(Ivan, 0, 210, TacticalStance::Standing);
	TacticalWorldSnapshot world;
	CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{20, 20}, TacticalSectorSnapshot{9, 2, 0, true}, TacticalTurnSnapshot{},
		{merc, Actor(Fox, 0, 211, TacticalStance::Prone), Actor(Guard, 1, 230, TacticalStance::Standing)}, {}, world) ==
		TacticalSnapshotCreateError::None, "the fixture is a world");
	const auto meant = [&](std::int32_t tile, bool held, std::int8_t level = 0) { return CoopClientJumpMeant(world, merc, tile, level, held); };
	CHECK(meant(212, false) == CoopClientJump::OverPerson, "over whoever lies there");
	CHECK(meant(250, false) == CoopClientJump::None, "not over somebody on their feet");
	CHECK(meant(208, false) == CoopClientJump::None, "a plain walk where nobody lies");
	CHECK(meant(208, true) == CoopClientJump::Held && meant(207, true) == CoopClientJump::Held && meant(270, true) == CoopClientJump::Held,
		"with stock's two keys two or three tiles in a straight line");
	CHECK(meant(206, true) == CoopClientJump::None && meant(211, true) == CoopClientJump::None && meant(232, true) == CoopClientJump::None &&
		meant(210, true) == CoopClientJump::None, "not four, not one, not across a corner, not on the spot");
	CHECK(meant(212, true, 1) == CoopClientJump::None && meant(-1, true) == CoopClientJump::None, "nor to another level or off the map");

	CHECK(CoopClientOffersExchange(5000, 5000) && CoopClientOffersExchange(5999, 5000) && !CoopClientOffersExchange(6000, 5000) &&
		CoopClientOffersExchange(7000, 5000), "changing places and talking take turns of a second");

	const auto even = [](int slot) { return slot == 20 || slot == 24 || slot == 30; };
	CHECK(CoopClientNextSlot(-1, 0, 40, even) == 20 && CoopClientNextSlot(20, 0, 40, even) == 24 && CoopClientNextSlot(30, 0, 40, even) == 20,
		"the look at the enemies goes round");
	CHECK(CoopClientNextSlot(24, 0, 40, [](int slot) { return slot == 24; }) == 24, "to the only one again");
	CHECK(CoopClientNextSlot(24, 0, 40, [](int) { return false; }) == -1, "and nowhere without any");
}
}

// Stock's own lines (New113Message, TacticalStr): the numbers in them are %i.
void Words()
{
	CHECK(CoopClientFillWords(L"Do you want to perform surgery on %s? (You can heal about %i Health, *: %i by blood bag use.)", L"Fox", 8, 12) ==
		L"Do you want to perform surgery on Fox? (You can heal about 8 Health, *: 12 by blood bag use.)", "both numbers of a surgery");
	CHECK(CoopClientFillWords(L"%s is unavailable. %d%% of %d", L"100% %d", 1, 2) == L"100% %d is unavailable. 1% of 2",
		"a name with a percent sign stays a name");
	CHECK(CoopClientFillWords(nullptr, L"Fox").empty() && CoopClientFillWords(L"Not now%", L"Fox") == L"Not now%", "a line without a place");
}

int main()
{
	Words();
	Pages();
	Orders();
	Cursors();
	Mouse();
	if (failures) return 1;
	std::puts("coop world use tests passed");
	return 0;
}
