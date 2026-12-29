// The co-op client's battle view: the book's two kinds of page, stock's cursor for every
// target and state, the marks on the tile, where a number stands, and people's fading.
#include "CoopClientBattleView.h"

#include <Multiplayer/CoopBattleView.h>
#include <Multiplayer/CoopTacticalPreview.h>

#include <cstdio>
#include <memory>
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

CoopBattlePerson Person(std::uint16_t slot)
{
	CoopBattlePerson person;
	person.slot = slot;
	person.incarnation = 70000u + slot;
	person.flags = CoopBattleFrozen | CoopBattleEscorted;
	person.side = 1;
	person.assignment = -1;
	person.civilianGroup = 7;
	person.soldierClass = 3;
	person.experience = 9;
	person.dataProfile = 300;
	person.drunk = 4;
	person.camouflage[0] = 100;
	person.camouflage[3] = -1;
	person.roles = {1, 12};
	person.gear = {{3, 211}, {CoopBattleGearAttachments + 11, 1700}};
	person.setSeenByWatcher(0);
	person.setSeenByWatcher(200);
	return person;
}

std::vector<std::uint8_t> Bytes(const CoopBattlePeople& people)
{
	CoopBookWriter page;
	WriteCoopBattlePeople(page, people);
	return page.bytes();
}
std::vector<std::uint8_t> Bytes(const CoopBattlePointer& pointer)
{
	CoopBookWriter page;
	WriteCoopBattlePointer(page, pointer);
	return page.bytes();
}

void PeoplePage()
{
	CoopBattlePeople people;
	people.worldGeneration = 0x0102030405060708ull;
	people.people = {Person(2), Person(160)};
	const std::vector<std::uint8_t> bytes = Bytes(people);
	CoopBattlePeople read;
	CHECK(ReadCoopBattlePeople(bytes, read) && read.worldGeneration == people.worldGeneration && read.people.size() == 2,
		"a page of people reads back");
	const CoopBattlePerson& person = read.people.back();
	CHECK(person.slot == 160 && person.incarnation == 70160u && person.has(CoopBattleFrozen) && person.has(CoopBattleEscorted) &&
		!person.has(CoopBattleNeutral) && person.side == 1 && person.assignment == -1 && person.civilianGroup == 7 &&
		person.soldierClass == 3 && person.experience == 9 && person.dataProfile == 300 && person.drunk == 4 &&
		person.camouflage[0] == 100 && person.camouflage[3] == -1 && person.roles == std::vector<std::uint8_t>{1, 12} &&
		person.gear.size() == 2 && person.gear[1].place == CoopBattleGearAttachments + 11 && person.gear[1].item == 1700,
		"every fact about a person comes back as it went");
	CHECK(person.seenByWatcher(0) && person.seenByWatcher(200) && !person.seenByWatcher(1) && !person.seenByWatcher(64) &&
		!person.seenByWatcher(CoopBattleWatchers), "who sees them comes back for each of the player's people");

	for (std::size_t size = 0; size < bytes.size(); ++size)
	{
		CoopBattlePeople kept;
		kept.worldGeneration = 5;
		CHECK(!ReadCoopBattlePeople({bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)}, kept) &&
			kept.worldGeneration == 5, "a page cut short is no page, and changes nothing");
	}
	std::vector<std::uint8_t> longer = bytes;
	longer.push_back(0);
	CHECK(!ReadCoopBattlePeople(longer, read), "nor is one with bytes to spare");
	const auto refused = [&](auto change) {
		CoopBattlePeople wrong;
		wrong.worldGeneration = 1;
		wrong.people = {Person(2)};
		change(wrong.people[0]);
		CoopBattlePeople output;
		return !ReadCoopBattlePeople(Bytes(wrong), output);
	};
	CHECK(refused([](CoopBattlePerson& p) { p.incarnation = 0; }), "a person has an identity");
	CHECK(refused([](CoopBattlePerson& p) { p.flags = CoopBattleEveryPersonFlag + 1; }), "unknown flags are refused");
	CHECK(refused([](CoopBattlePerson& p) { p.drunk = 5; }), "so is a sixth level of drink");
	CHECK(refused([](CoopBattlePerson& p) { p.gear = {{CoopBattleGearPlaces, 1}}; }), "gear hangs on a known place");
	CHECK(refused([](CoopBattlePerson& p) { p.gear = {{3, 0}}; }), "and is something");
}

void FullPage()
{
	// The most a page can hold: everybody with every picture, every piece and every watcher.
	auto people = std::make_unique<CoopBattlePeople>();
	people->worldGeneration = 1;
	for (std::size_t i = 0; i < MaximumCoopBattlePeoplePerPage; ++i)
	{
		CoopBattlePerson person = Person(static_cast<std::uint16_t>(i));
		person.roles.assign(MaximumCoopBattleRoles + 3, 5);
		person.gear.assign(MaximumCoopBattleGear + 3, CoopBattleGear{3, 0xffff});
		for (unsigned watcher = 0; watcher < CoopBattleWatchers; ++watcher) person.setSeenByWatcher(watcher);
		people->people.push_back(person);
	}
	const std::vector<std::uint8_t> bytes = Bytes(*people);
	auto read = std::make_unique<CoopBattlePeople>();
	CHECK(bytes.size() <= MaximumCoopBookPageBytes, "the largest page of people fits in the book");
	CHECK(ReadCoopBattlePeople(bytes, *read) && read->people.size() == MaximumCoopBattlePeoplePerPage &&
		read->people.back().roles.size() == MaximumCoopBattleRoles && read->people.back().gear.size() == MaximumCoopBattleGear,
		"and reads back, with what stock can draw");
	// An ordinary battle: 20 mercs and 60 enemies.
	auto battle = std::make_unique<CoopBattlePeople>();
	battle->worldGeneration = 1;
	for (std::uint16_t i = 0; i < 80; ++i) battle->people.push_back(Person(i));
	CHECK(Bytes(*battle).size() < 5000, "an ordinary battle takes a few kilobytes");
}

void PointerPage()
{
	CoopBattlePointer pointer;
	pointer.requestId = 0x1122334455ull;
	pointer.flags = CoopPointerBlocked | CoopPointerUnheard;
	pointer.level = 1;
	pointer.actionGrid = 13000;
	pointer.steps = {{12000, 1, 9, 0}, {12001, 8, 16, 4}, {12161, 3, 12, 2}};
	const std::vector<std::uint8_t> bytes = Bytes(pointer);
	CoopBattlePointer read;
	CHECK(ReadCoopBattlePointer(bytes, read) && read.requestId == pointer.requestId && read.flags == pointer.flags &&
		read.level == 1 && read.actionGrid == 13000 && read.steps == pointer.steps && read.has(CoopPointerBlocked) &&
		!read.has(CoopPointerCannotMove), "a path and what is in its way read back");
	for (std::size_t size = 0; size < bytes.size(); ++size)
		CHECK(!ReadCoopBattlePointer({bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)}, read),
			"a pointer cut short is none");
	pointer.steps.assign(MaximumCoopBattleSteps + 40, CoopBattleStep{1, 1, 9, 0});
	const std::vector<std::uint8_t> longest = Bytes(pointer);
	CHECK(ReadCoopBattlePointer(longest, read) && read.steps.size() == MaximumCoopBattleSteps && longest.size() < 2048,
		"the longest path stays small");
	const auto refused = [](auto change) {
		CoopBattlePointer wrong;
		wrong.requestId = 9;
		wrong.steps = {{5, 1, 9, 0}};
		change(wrong);
		CoopBattlePointer output;
		return !ReadCoopBattlePointer(Bytes(wrong), output);
	};
	CHECK(!refused([](CoopBattlePointer&) {}), "the plain one is fine");
	CHECK(refused([](CoopBattlePointer& p) { p.requestId = 0; }) && refused([](CoopBattlePointer& p) { p.level = 2; }) &&
		refused([](CoopBattlePointer& p) { p.actionGrid = -2; }) && refused([](CoopBattlePointer& p) { p.steps[0].grid = -1; }) &&
		refused([](CoopBattlePointer& p) { p.steps[0].colour = 5; }), "what cannot be is refused");
}

using Cursor = FullEngineCoopClientCursor;
CoopClientBattleCursorInput Over(Cursor choice)
{
	CoopClientBattleCursorInput input;
	input.choice = choice;
	input.turnBased = true;
	input.answered = true;
	return input;
}

void MoveCursors()
{
	struct Row { CoopClientGait gait; std::uint16_t moves, confirms, all; };
	for (const Row& row : {Row{CoopClientGait::Walk, MOVE_WALK_UICURSOR, CONFIRM_MOVE_WALK_UICURSOR, ALL_MOVE_WALK_UICURSOR},
			Row{CoopClientGait::Run, MOVE_RUN_UICURSOR, CONFIRM_MOVE_RUN_UICURSOR, ALL_MOVE_RUN_UICURSOR},
			Row{CoopClientGait::Swat, MOVE_SWAT_UICURSOR, CONFIRM_MOVE_SWAT_UICURSOR, ALL_MOVE_SWAT_UICURSOR},
			Row{CoopClientGait::Prone, MOVE_PRONE_UICURSOR, CONFIRM_MOVE_PRONE_UICURSOR, ALL_MOVE_PRONE_UICURSOR},
			Row{CoopClientGait::Vehicle, MOVE_VEHICLE_UICURSOR, CONFIRM_MOVE_VEHICLE_UICURSOR, ALL_MOVE_VEHICLE_UICURSOR}})
	{
		CoopClientBattleCursorInput input = Over(Cursor::Walk);
		input.gait = row.gait;
		CHECK(ChooseCoopClientBattleCursor(input) == row.moves, "a turn-based move shows its own gait");
		input.armed = true;
		CHECK(ChooseCoopClientBattleCursor(input) == row.confirms, "the confirming click has its own picture");
		input.wholeSquad = true;
		CHECK(ChooseCoopClientBattleCursor(input) == row.all, "and so has everybody's move");
		input.turnBased = false;
		CHECK(ChooseCoopClientBattleCursor(input) == ALL_MOVE_REALTIME_UICURSOR, "in real time there is one for all gaits");
		input.wholeSquad = false;
		CHECK(ChooseCoopClientBattleCursor(input) == CONFIRM_MOVE_REALTIME_UICURSOR, "while the button is down");
		input.armed = false;
		CHECK(ChooseCoopClientBattleCursor(input) == MOVE_REALTIME_UICURSOR, "and before");
	}
	CoopClientBattleCursorInput input = Over(Cursor::Run);
	input.flags = CoopPointerCannotMove;
	CHECK(ChooseCoopClientBattleCursor(input) == CANNOT_MOVE_UICURSOR, "a tile nobody can stand on has the cross");
	input.answered = false;
	CHECK(ChooseCoopClientBattleCursor(input) == MOVE_WALK_UICURSOR, "an old answer says nothing about this tile");
	input.answered = true;
	input.otherHeight = true;
	CHECK(ChooseCoopClientBattleCursor(input) == FLOATING_X_UICURSOR, "another height has the floating cross");
	input.overFriend = true;
	CHECK(ChooseCoopClientBattleCursor(input) == NO_UICURSOR, "over a friend the ring stands for the mouse");
}

void AimCursors()
{
	CoopClientBattleCursorInput input = Over(Cursor::Target);
	const auto is = [&](std::uint16_t cursor) { return ChooseCoopClientBattleCursor(input) == cursor; };
	CHECK(is(ACTION_SHOOT_UICURSOR), "a gun with nobody locked");
	input.flags = CoopPointerOutOfRange;
	CHECK(is(ACTION_FLASH_SHOOT_UICURSOR), "flashes out of range");
	input.flags = CoopPointerOutOfRange | CoopPointerBlocked;
	CHECK(is(ACTION_NOCHANCE_SHOOT_UICURSOR), "is black where the shot does not get");
	input.flags = CoopPointerEmpty | CoopPointerBlocked;
	CHECK(is(BAD_RELOAD_UICURSOR), "an empty gun with nothing to load");
	input.flags = CoopPointerEmpty | CoopPointerReload;
	CHECK(is(GOOD_RELOAD_UICURSOR), "or with something");
	input.flags = 0;
	input.burst = true;
	CHECK(is(ACTION_TARGETBURST_UICURSOR), "a burst");
	input.flags = CoopPointerBlocked;
	CHECK(is(ACTION_NOCHANCE_BURST_UICURSOR), "a burst that does not get there");
	input.flags = CoopPointerOutOfRange;
	CHECK(is(ACTION_FLASH_BURST_UICURSOR), "a burst too far");
	input.burst = false;
	input.throwingKnife = true;
	CHECK(is(FLASH_THROW_UICURSOR), "a throwing knife too far");
	input.flags = CoopPointerBlocked;
	CHECK(is(BAD_THROW_UICURSOR), "a throwing knife that does not get there");
	input.flags = 0;
	CHECK(is(GOOD_THROW_UICURSOR), "a throwing knife");

	input = Over(Cursor::Target);
	input.locked = true;
	for (std::uint8_t aim = 0; aim < 9; ++aim)
	{
		input.aim = aim;
		CHECK(is(static_cast<std::uint16_t>(ACTION_TARGETAIM1_UICURSOR + aim)), "each click of aim closes the ring a little");
	}
	input.aim = 40;
	CHECK(is(ACTION_TARGETAIM9_UICURSOR), "an unknown aim is the last of them");
	input.aim = 0;
	input.flags = CoopPointerTooDear;
	CHECK(is(ACTION_TARGETRED_UICURSOR), "too dear is red");
	input.burst = true;
	CHECK(is(ACTION_TARGETREDBURST_UICURSOR), "and a burst too");
	input.flags = 0;
	CHECK(is(ACTION_TARGETCONFIRMBURST_UICURSOR), "a locked burst");
	input.spread = true;
	CHECK(is(ACTION_TARGETREDBURST_UICURSOR), "a burst drawn over several tiles");
	input.locked = false;
	CHECK(is(ACTION_TARGETREDBURST_UICURSOR), "in real time too, where nothing is locked");
	input.locked = true;
	input.spread = false;
	input.burst = false;
	input.flags = CoopPointerNextAimTooDear;
	CHECK(is(ACTION_TARGETAIMCANT1_UICURSOR), "no points for more aim");
	input.aim = 8;
	CHECK(is(ACTION_TARGETAIMCANT5_UICURSOR), "at the last ring too");
	input.flags = 0;
	input.fullRing = true;
	CHECK(is(ACTION_TARGETAIMFULL_UICURSOR), "the ring is full");
	input.aim = 3;
	CHECK(is(ACTION_TARGETAIMYELLOW3_UICURSOR), "or yellow for a gun with less aim");
	input.throwingKnife = true;
	CHECK(is(ACTION_THROWAIMYELLOW3_UICURSOR), "the throwing knife has its own rings");
	input.fullRing = false;
	CHECK(is(ACTION_THROWAIM4_UICURSOR), "the throwing knife's fourth");

	for (const bool punch : {true, false})
	{
		input = Over(punch ? Cursor::Punch : Cursor::Knife);
		CHECK(is(punch ? ACTION_PUNCH_GRAY : KNIFE_REG_UICURSOR), "a blow at nobody");
		input.overPerson = true;
		CHECK(is(punch ? ACTION_PUNCH_RED : KNIFE_HIT_UICURSOR), "a blow at somebody");
		input.locked = true;
		CHECK(is(punch ? ACTION_PUNCH_RED_AIM1_UICURSOR : KNIFE_HIT_AIM1_UICURSOR), "a locked blow");
		input.aim = 1;
		CHECK(is(punch ? ACTION_PUNCH_RED_AIM2_UICURSOR : KNIFE_HIT_AIM2_UICURSOR), "an aimed blow");
		input.fullRing = true;
		CHECK(is(punch ? ACTION_PUNCH_YELLOW_AIM2_UICURSOR : KNIFE_YELLOW_AIM2_UICURSOR), "a blow aimed as far as it goes");
		input.otherLevel = true;
		CHECK(is(punch ? ACTION_PUNCH_GRAY : KNIFE_REG_UICURSOR), "nobody strikes from one level to the other");
		input = Over(punch ? Cursor::Punch : Cursor::Knife);
		input.overPerson = input.overSelf = true;
		CHECK(is(punch ? ACTION_PUNCH_GRAY : KNIFE_REG_UICURSOR), "nor themselves");
	}
}

void AimClicks()
{
	using Click = CoopClientAimClick;
	CHECK(CoopClientAimClickAt(0, 4, false, false) == Click::More && CoopClientAimClickAt(3, 4, false, false) == Click::More,
		"each right-click aims a little longer");
	CHECK(CoopClientAimClickAt(4, 4, false, false) == Click::Ring, "at the gun's limit the ring turns yellow first");
	CHECK(CoopClientAimClickAt(4, 4, false, true) == Click::Again, "and the next one starts over");
	CHECK(CoopClientAimClickAt(2, 4, true, false) == Click::Ring && CoopClientAimClickAt(2, 4, true, true) == Click::Again,
		"so it is at the last aim the merc can pay");
	CHECK(CoopClientAimClickAt(0, 0, false, false) == Click::Ring && CoopClientAimClickAt(0, 0, false, true) == Click::Again,
		"a weapon nobody aims has the ring alone");
}

// The server's last word stands while the same question is asked again.
void StandingAnswers()
{
	CoopClientStandingAnswer<int> standing;
	CoopTacticalPreviewResult price;
	price.request.requestId = 5;
	price.computed = true;
	price.actionPoints = 12;
	CoopBattlePointer page;
	page.requestId = 5;
	page.flags = CoopPointerBlocked;
	standing.refresh(1, 0, &price, &page);
	CHECK(!standing.priced && !standing.said, "a question nobody asked has no answer");
	standing.refresh(1, 6, &price, &page);
	CHECK(!standing.priced && !standing.said, "the answer to another request is none");
	standing.refresh(1, 5, &price, nullptr);
	CHECK(standing.priced && standing.price.actionPoints == 12 && !standing.said, "the price may come before the rest");
	standing.refresh(1, 5, &price, &page);
	CHECK(standing.said && standing.view.has(CoopPointerBlocked), "which follows");
	standing.refresh(1, 7, &price, &page);
	CHECK(standing.priced && standing.price.actionPoints == 12 && standing.said && standing.view.requestId == 5,
		"asked again, the old answer stands");
	price.request.requestId = page.requestId = 7;
	price.actionPoints = 9;
	page.flags = 0;
	standing.refresh(1, 7, &price, &page);
	CHECK(standing.price.actionPoints == 9 && standing.view.requestId == 7 && !standing.view.has(CoopPointerBlocked),
		"until the new one is here");
	standing.refresh(2, 7, nullptr, nullptr);
	CHECK(!standing.priced && !standing.said, "another question starts without one");

	CoopBattlePointer way;
	CHECK(!CoopClientMayGoOn(way), "without a way nobody goes on");
	way.steps = {{101, 1, 9, 2}, {102, 1, 9, 4}};
	CHECK(CoopClientMayGoOn(way), "points for the first step are enough");
	way.steps.front().colour = 4;
	CHECK(!CoopClientMayGoOn(way), "but those it takes");
}

void OtherCursors()
{
	CoopClientBattleCursorInput input = Over(Cursor::Door);
	const auto is = [&](std::uint16_t cursor) { return ChooseCoopClientBattleCursor(input) == cursor; };
	CHECK(is(NORMALHANDCURSOR_UICURSOR), "a hand over a door");
	input.armed = true;
	CHECK(is(OKHANDCURSOR_UICURSOR), "that takes it");
	input = Over(Cursor::Talk);
	CHECK(is(TALK_A_UICURSOR), "somebody to talk to");
	input.flags = CoopPointerUnheard;
	CHECK(is(TALK_OUT_RANGE_A_UICURSOR), "who does not hear the merc");
	input = Over(Cursor::TalkNobody);
	CHECK(is(TALK_OUT_RANGE_NA_UICURSOR), "nobody to talk to over there");
	input.inTalkRange = true;
	CHECK(is(TALK_NA_UICURSOR), "or here");
	input = Over(Cursor::ExitGrid);
	CHECK(is(EXIT_GRID_UICURSOR), "a way out");
	input.armed = true;
	CHECK(is(CONFIRM_EXIT_GRID_UICURSOR), "a way out that was clicked");
	input.exitAllowed = false;
	CHECK(is(NOEXIT_GRID_UICURSOR), "a way out nobody may take now");
	input = Over(Cursor::Pickup);
	CHECK(is(NORMALHANDCURSOR_UICURSOR), "a pile in real time");
	input = Over(Cursor::PickupCombat);
	CHECK(is(OKHANDCURSOR_UICURSOR), "a pile in a turn");
	input = Over(Cursor::AidActive);
	CHECK(is(ACTION_FIRSTAID_RED), "somebody to treat");
	for (const Cursor own : {Cursor::Normal, Cursor::HeldItem, Cursor::Waiting, Cursor::ExitNorth, Cursor::ConfirmExitWest,
			Cursor::MapFoot, Cursor::MapConfirm})
	{
		input = Over(own);
		CHECK(is(CoopClientOwnCursor), "the client's own picture stands");
	}
}

void TileMarks()
{
	const auto same = [](const CoopClientTileMark& mark, int ground, int roof, bool below = false) {
		return mark.ground == ground && mark.roof == roof && mark.below == below;
	};
	constexpr std::uint32_t move = UICURSOR_FREEFLOWING | UICURSOR_SHOWTILEAPDEPENDENT | UICURSOR_DONTSHOW2NDLEVEL;
	CHECK(same(ChooseCoopClientTileMark(move, 2, false, false, false), 2, 0), "the plain mark of a move");
	CHECK(same(ChooseCoopClientTileMark(move, 2, false, false, true), 6, 0), "without the points for it");
	CHECK(same(ChooseCoopClientTileMark(move, 2, false, true, false), 9, 0), "a sneaking merc's");
	CHECK(same(ChooseCoopClientTileMark(move, 2, false, true, true), 10, 0), "a sneaking merc's without the points");
	CHECK(same(ChooseCoopClientTileMark(move, 2, true, true, false), 14, 9), "on a roof the shadow lies below");
	constexpr std::uint32_t confirm = UICURSOR_SNAPPING | UICURSOR_SHOWTILE | UICURSOR_DONTSHOW2NDLEVEL;
	CHECK(same(ChooseCoopClientTileMark(confirm, 4, false, true, true), 4, 0), "a confirmed move has one mark");
	CHECK(same(ChooseCoopClientTileMark(confirm, 4, true, false, false), 3, 4), "and its shadow");
	CHECK(same(ChooseCoopClientTileMark(UICURSOR_FREEFLOWING, 2, false, false, false), 0, 0), "a gun marks no tile");
	CHECK(same(ChooseCoopClientTileMark(UICURSOR_FREEFLOWING, 2, true, false, false), 14, 0, true), "but below a roof");
	CHECK(same(ChooseCoopClientTileMark(UICURSOR_FREEFLOWING | UICURSOR_DONTSHOW2NDLEVEL, 2, true, false, false), 0, 0),
		"unless stock says not");
}

void NumberPlaces()
{
	const auto at = [](std::uint16_t cursor, bool centred, bool onTile, int x, int y) {
		const CoopClientNumberPlace place = CoopClientCursorNumberPlace(cursor);
		return place.centred == centred && place.onTile == onTile && place.x == x && place.y == y;
	};
	CHECK(at(MOVE_WALK_UICURSOR, false, false, 16, 14) && at(MOVE_RUN_UICURSOR, false, false, 16, 14) &&
		at(MOVE_VEHICLE_UICURSOR, false, false, 16, 14) && at(MOVE_SWAT_UICURSOR, false, false, 16, 10) &&
		at(MOVE_PRONE_UICURSOR, false, false, 16, 9), "each gait has its place for the number");
	CHECK(at(CONFIRM_MOVE_WALK_UICURSOR, false, true, 0, 0) && at(ALL_MOVE_VEHICLE_UICURSOR, false, true, 0, 0),
		"a confirmed move's number stands on the tile");
	CHECK(at(OKHANDCURSOR_UICURSOR, false, false, 22, 15) && at(TALK_A_UICURSOR, false, false, 8, 3) &&
		at(LOOK_UICURSOR, false, false, 14, 7) && at(ACTION_TARGETAIM1_UICURSOR, true, false, 0, 0),
		"hands, talk, the look round and aim have theirs");
}

void Fading()
{
	CHECK(CoopClientFadeAt(false, 4, 0).fading && CoopClientFadeAt(false, 4, 0).level == CoopClientFadeDark,
		"somebody comes out of the dark");
	CHECK(CoopClientFadeAt(false, 4, 60).level == CoopClientFadeDark - 1 && CoopClientFadeAt(false, 4, 7 * 60 + 59).fading &&
		!CoopClientFadeAt(false, 4, 8 * 60).fading && !CoopClientFadeAt(false, 4, 8 * 60).gone,
		"a shade every 60 ms, until they stand in the light of the ground");
	CHECK(CoopClientFadeAt(true, 4, 0).fading && CoopClientFadeAt(true, 4, 0).level == 4 &&
		CoopClientFadeAt(true, 4, 7 * 60).level == 11 && !CoopClientFadeAt(true, 4, 7 * 60).gone &&
		CoopClientFadeAt(true, 4, 8 * 60).gone, "and goes back into it, and then is gone");
	CHECK(CoopClientFadeAt(true, 0x34, 0).level == 4, "only the shade of the ground counts");
	CHECK(CoopClientFadeAt(true, 15, 0).gone && !CoopClientFadeAt(false, 15, 0).fading, "in the dark nobody fades");
	CHECK(CoopClientFadeAt(false, 4, ~std::uint64_t{0}).level == 4 && CoopClientFadeAt(true, 4, ~std::uint64_t{0} / 2).gone,
		"however long ago");
}

void PointerQuestion()
{
	CoopTacticalPreviewRequest ask;
	ask.sessionEpoch = 7;
	ask.worldGeneration = 3;
	ask.requestId = 44;
	ask.shooter = {1, 2};
	ask.kind = CoopTacticalPreviewKind::Pointer;
	ask.destination = 0x0102a3;
	CoopTacticalPreviewRequestBytes bytes{};
	CoopTacticalPreviewRequest read;
	for (std::uint8_t kind = 1; kind <= 14; ++kind)
	{
		ask.aim = kind;
		CHECK(EncodeCoopTacticalPreviewRequest(ask, bytes) && DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), read) &&
			SameCoopTacticalPreviewRequest(read, ask) && read.destination == 0x0102a3, "each question about the pointer travels");
	}
	for (const std::uint8_t kind : {std::uint8_t(0), std::uint8_t(15)})
	{
		ask.aim = kind;
		CHECK(!EncodeCoopTacticalPreviewRequest(ask, bytes), "an unknown question does not");
	}
	ask.aim = 1;
	ask.destination = -1;
	CHECK(!EncodeCoopTacticalPreviewRequest(ask, bytes), "nor one about no tile");
	ask.destination = 5;
	ask.target = {40, 9};
	CHECK(!EncodeCoopTacticalPreviewRequest(ask, bytes), "nor one that names a person");
}
}

int main()
{
	PeoplePage();
	FullPage();
	PointerPage();
	MoveCursors();
	AimCursors();
	AimClicks();
	StandingAnswers();
	OtherCursors();
	TileMarks();
	NumberPlaces();
	Fading();
	PointerQuestion();
	std::printf("co-op battle view: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
