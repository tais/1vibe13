#include "Ja2/CoopClientRadarPolicy.h"
#include <cstdio>
#include <vector>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

using Event = CoopClientRadarEvent;
using Act = CoopClientRadarAct;

void NightAndBlink()
{
	constexpr std::uint32_t Hour = 3600, Day = 24 * Hour;
	CHECK(CoopClientNightAt(0) && CoopClientNightAt(7 * Hour - 1) && !CoopClientNightAt(7 * Hour),
		"it is night until seven");
	CHECK(!CoopClientNightAt(21 * Hour - 1) && CoopClientNightAt(21 * Hour) && CoopClientNightAt(Day - 1),
		"and from nine in the evening");
	CHECK(!CoopClientNightAt(12 * Day + 13 * Hour) && CoopClientNightAt(12 * Day + 23 * Hour), "on every day");
	CHECK(CoopClientRadarNight(true, 0) && !CoopClientRadarNight(true, 1) && !CoopClientRadarNight(false, 0),
		"the radar of a cellar has no night");
	CHECK(!CoopClientRadarFlash(0) && !CoopClientRadarFlash(399) && CoopClientRadarFlash(400) &&
		CoopClientRadarFlash(799) && !CoopClientRadarFlash(800), "the selected merc's dot blinks as stock's");
}

void Radar()
{
	CoopClientRadarInput input;
	CHECK(input.handle(Event::LeftPress, false, true, false, false) == Act::CentreOnRadarPoint,
		"a press on the radar moves the view");
	CHECK(input.handle(Event::LeftRelease, false, true, false, false) == Act::Swallow, "its release does nothing");
	CHECK(input.handle(Event::LeftPress, false, false, false, false) == Act::PassOn &&
		input.handle(Event::LeftRelease, false, false, false, false) == Act::PassOn, "a click in the view stays the view's");
	CHECK(input.handle(Event::LeftPress, false, true, false, false) == Act::CentreOnRadarPoint &&
		input.handle(Event::LeftRelease, false, false, false, false) == Act::Swallow,
		"a press on the radar let go over the world orders nobody to walk there");
	CHECK(input.handle(Event::LeftPress, false, false, false, false) == Act::PassOn &&
		input.handle(Event::LeftRelease, false, true, false, false) == Act::Swallow,
		"a release over the radar is no click on it");
	CHECK(input.handle(Event::RightPress, false, true, false, false) == Act::OpenMap &&
		input.handle(Event::RightRelease, true, true, false, false) == Act::Swallow, "the right button opens the overhead map");
	CHECK(input.handle(Event::RightPress, false, false, false, false) == Act::PassOn &&
		input.handle(Event::RightRelease, false, false, false, false) == Act::PassOn, "and is the view's elsewhere");
	CHECK(input.handle(Event::OtherMouse, false, true, false, false) == Act::Swallow &&
		input.handle(Event::OtherMouse, false, false, false, false) == Act::PassOn, "the wheel over the radar turns nothing");
}

void Drag()
{
	CoopClientRadarInput input;
	CHECK(!input.drag(false, false, true, 10, 10) && !input.drag(false, false, true, 11, 10),
		"the mouse alone moves nothing");
	CHECK(!input.drag(true, false, true, 11, 10), "nor does a button held still");
	CHECK(input.drag(true, false, true, 12, 10) && input.drag(true, false, true, 12, 11),
		"with the button down the view follows the mouse");
	CHECK(!input.drag(true, false, false, 90, 11) && input.drag(true, false, true, 12, 11),
		"not off the radar, and again when it comes back");
	CHECK(!input.drag(true, true, true, 14, 11), "nor under the overhead map");
}

void OverheadMap()
{
	CoopClientRadarInput input;
	CHECK(input.handle(Event::KeyInsert, false, false, false, false) == Act::OpenMap &&
		input.handle(Event::KeyInsert, true, false, false, false) == Act::CloseMap, "Insert opens and closes it");
	CHECK(input.handle(Event::KeyEscape, true, false, false, false) == Act::CloseMap &&
		input.handle(Event::KeyEscape, false, false, false, false) == Act::PassOn, "Esc closes it, and else is the view's");
	CHECK(input.handle(Event::OtherKey, true, false, false, false) == Act::Swallow &&
		input.handle(Event::OtherKey, false, false, false, false) == Act::PassOn, "no order goes out under the map");
	CHECK(input.handle(Event::KeyLeave, true, false, false, true) == Act::PassOn &&
		input.handle(Event::KeyRelease, true, false, false, false) == Act::PassOn, "Alt+X and every release pass on");
	CHECK(input.handle(Event::LeftPress, true, false, false, false) == Act::Swallow &&
		input.handle(Event::LeftRelease, true, false, false, false) == Act::CentreOnMapPoint, "a click on the map goes there");
	CHECK(input.handle(Event::LeftPress, true, true, false, false) == Act::CloseMap &&
		input.handle(Event::LeftRelease, false, true, false, false) == Act::Swallow, "a click on the radar only closes it");
	CHECK(input.handle(Event::RightPress, true, false, false, false) == Act::CloseMap &&
		input.handle(Event::RightRelease, false, false, false, false) == Act::Swallow,
		"the right button closes it, and its release changes no cursor");
	CHECK(input.handle(Event::OtherMouse, true, false, false, false) == Act::Swallow, "the wheel does nothing over it");
}

void Lines()
{
	CoopClientRadarInput input;
	CHECK(input.handle(Event::KeyF12, false, false, false, false) == Act::ClearLines &&
		input.handle(Event::KeyF12, false, false, true, false) == Act::ClearLinesAndQueue,
		"F12 takes the lines away, and Ctrl+F12 the waiting ones too");
	CHECK(input.handle(Event::KeyF12, false, false, false, true) == Act::PassOn, "Alt+F12 is not a player's key");
	CHECK(input.handle(Event::KeyF12, true, false, false, false) == Act::Swallow, "under the map there are no lines");
}

void Picture()
{
	CoopClientOverheadPicture picture;
	picture.open(5, false, 1000);
	CHECK(!picture.stale(5, 9000), "an unchanged world keeps its picture");
	CHECK(!picture.stale(6, 1999) && picture.stale(6, 2000) && !picture.stale(6, 5000),
		"a changed one is drawn again, once, and not more than once a second");
	CHECK(!picture.interrupted(false) && picture.interrupted(true) && !picture.interrupted(true) &&
		!picture.interrupted(false) && picture.interrupted(true), "a fight that begins closes the map");
	picture.open(7, true, 0);
	CHECK(!picture.interrupted(true), "a fight that was on already does not");
}

CoopGroundItemSummary Ground(std::uint32_t slot, std::uint16_t item, std::uint8_t count,
	CoopGroundReach reach = CoopGroundReach::OwnTile)
{
	CoopGroundItemSummary ground;
	ground.id.slot = slot;
	ground.id.incarnation = 1;
	ground.summary.item = item;
	ground.summary.count = count;
	ground.reach = reach;
	return ground;
}

CoopNearbyLootMarker Marker(std::int32_t grid, std::int8_t level = 0)
{
	CoopNearbyLootMarker marker;
	marker.grid = grid;
	marker.level = level;
	return marker;
}

void KnownItems()
{
	CoopOwnerInventorySnapshot ira, dimitri;
	ira.groundGrid = 505;
	ira.groundLevel = 0;
	ira.groundItems = {Ground(3, 40, 2), Ground(4, 41, 1)};
	ira.nearbyLoot = {Marker(505), Marker(505, 1), Marker(620)};
	dimitri.groundGrid = 505;
	dimitri.groundLevel = 0;
	dimitri.groundItems = {Ground(4, 41, 1)};
	dimitri.nearbyLoot = {Marker(620), Marker(700)};
	const CoopOwnerInventorySnapshot* const owners[] = {&ira, nullptr, &dimitri};
	std::vector<CoopClientKnownItem> known{{1, 0, 1, 1}};
	CollectCoopClientKnownItems(owners, 3, 100, 100, {}, known);
	const std::vector<CoopClientKnownItem> expected{
		{505, 0, 2, 40}, {505, 0, 1, 41}, {505, 1, 0, 0}, {620, 0, 0, 0}, {700, 0, 0, 0}};
	CHECK(known == expected,
		"what is in reach has its name once, every other known place one nameless mark, and roof and ground stay apart");

	// What the team sees across the sector has its name, too, but for the pile that is
	// listed whole; and it takes the nameless mark's place.
	CollectCoopClientKnownItems(owners, 3, 100, 100, {{505, 0, 9, 40}, {505, 1, 1, 43}, {620, 0, 3, 41}, {9000, 0, 1, 42}}, known);
	const std::vector<CoopClientKnownItem> withSeen{
		{505, 0, 2, 40}, {505, 0, 1, 41}, {505, 1, 1, 43}, {620, 0, 3, 41}, {9000, 0, 1, 42}, {700, 0, 0, 0}};
	CHECK(known == withSeen, "what the team sees is named wherever it lies");

	// Nothing that is not on this map, and nothing that is no item.
	CoopOwnerInventorySnapshot stray;
	stray.groundGrid = 505;
	stray.groundLevel = 2;
	stray.groundItems = {Ground(3, 40, 1)};
	stray.nearbyLoot = {Marker(-1), Marker(5, 2), Marker(5, -1)};
	CoopOwnerInventorySnapshot outside;
	outside.groundGrid = 10000;
	outside.groundLevel = 0;
	outside.groundItems = {Ground(3, 40, 1), Ground(4, 0, 1)};
	const CoopOwnerInventorySnapshot* const strays[] = {&stray, &outside};
	CollectCoopClientKnownItems(strays, 2, 100, 100, {}, known);
	CHECK(known.empty(), "a place off the map or a nameless item in reach is not shown");
	CollectCoopClientKnownItems(nullptr, 0, 100, 100, {}, known);
	CHECK(known.empty(), "no merc knows nothing");
}
}

int main()
{
	NightAndBlink();
	Radar();
	Drag();
	OverheadMap();
	Lines();
	Picture();
	KnownItems();
	if (failures) return 1;
	std::printf("coop client radar tests passed\n");
	return 0;
}
