#include "CoopSecuredSectorStop.h"
#include <cstdio>
#include <initializer_list>

using namespace CoopSession;
using Step = CoopSecuredSectorStopStep;
namespace { int failures = 0; }
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

int main()
{
	CoopSecuredSectorStopInput in;
	in.campaignEntered = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::StopNow, "a stop on the map is immediate");
	in.securedSector = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::BeginReturn, "a stop in a secured sector returns to the map first");
	auto returning = in; returning.securedSector = false; returning.returning = true;
	CHECK(EvaluateCoopSecuredSectorStop(returning) == Step::BeginReturn, "a players' return already under way is awaited");
	in.returnActive = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::KeepReturning, "the server keeps running until the return completes");
	in.securedSector = false; in.returning = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::KeepReturning, "unloading and the map checkpoint are awaited too");
	in.returning = false; in.strategicIdle = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::StopNow, "back on the map: stop with the final checkpoint");
	in.talking = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::WaitForLine, "back on the map with a merc talking: wait for the line");
	in.talking = false; in.strategicIdle = false;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::StopNow, "hostiles back (neither secured nor returning): stop at once");
	in.securedSector = true; in.deadlinePassed = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::StopNow, "a return that cannot finish in time stops at once");
	in.deadlinePassed = false; in.forced = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::StopNow, "a second signal stops at once");
	in.forced = false; in.failed = true;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::StopNow, "a failed runtime never defers");
	in.failed = false; in.campaignEntered = false;
	CHECK(EvaluateCoopSecuredSectorStop(in) == Step::StopNow, "before the campaign there is nothing to save");
	CoopSecuredSectorStopInput map;
	map.campaignEntered = map.strategicIdle = map.talking = true;
	CHECK(EvaluateCoopSecuredSectorStop(map) == Step::WaitForLine, "a stop on the map waits for a merc's line");
	auto changed = map; changed.lineDeadlinePassed = true;
	CHECK(EvaluateCoopSecuredSectorStop(changed) == Step::StopNow, "a line that never ends does not hold the stop");
	changed = map; changed.forced = true;
	CHECK(EvaluateCoopSecuredSectorStop(changed) == Step::StopNow, "a second signal does not wait for a line");
	changed = map; changed.failed = true;
	CHECK(EvaluateCoopSecuredSectorStop(changed) == Step::StopNow, "a failed runtime does not wait for a line");
	changed = map; changed.talking = false;
	CHECK(EvaluateCoopSecuredSectorStop(changed) == Step::StopNow, "once the line ends the stop goes on");
	changed = map; changed.strategicIdle = false;
	CHECK(EvaluateCoopSecuredSectorStop(changed) == Step::StopNow, "a line elsewhere than on the map changes nothing");

	// A box with a single button is open; the server has pressed it.
	for (const bool onTheMap : {true, false})
	{
		CoopSecuredSectorStopInput box;
		box.campaignEntered = box.answering = true; box.strategicIdle = onTheMap;
		CHECK(EvaluateCoopSecuredSectorStop(box) == Step::WaitForLine, "the stop waits until the box is gone, also after a lost battle");
		changed = box; changed.lineDeadlinePassed = true;
		CHECK(EvaluateCoopSecuredSectorStop(changed) == Step::StopNow, "a box that does not go does not hold the stop");
		changed = box; changed.forced = true;
		CHECK(EvaluateCoopSecuredSectorStop(changed) == Step::StopNow, "a second signal does not wait for a box");
		changed = box; changed.failed = true;
		CHECK(EvaluateCoopSecuredSectorStop(changed) == Step::StopNow, "nor does a failed runtime");
		changed = box; changed.answering = false; changed.returning = !onTheMap;
		CHECK(EvaluateCoopSecuredSectorStop(changed) == (onTheMap ? Step::StopNow : Step::BeginReturn),
			"then the stop goes on, from a lost battle over the way back to the map");
	}

	// A loaded sector with enemies about.
	using Battle = CoopBattleStopStep;
	CoopBattleStopInput battle;
	battle.campaignEntered = battle.unsecuredSector = true;
	CHECK(EvaluateCoopBattleStop(battle) == Battle::Begin, "a stop in real time with enemies about is put off, as in a battle");
	battle.active = battle.enemiesLeft = battle.quiet = true;
	CHECK(EvaluateCoopBattleStop(battle) == Battle::EnterCombat, "a battle in real time starts its turns again to be saved");
	auto variant = battle; variant.quiet = false;
	CHECK(EvaluateCoopBattleStop(variant) == Battle::Wait, "a shot, a blast or a line ends first");
	variant = battle; variant.enemiesLeft = false;
	CHECK(EvaluateCoopBattleStop(variant) == Battle::Wait, "with no enemy left the sector is about to be secured");
	variant.unsecuredSector = false;
	CHECK(EvaluateCoopBattleStop(variant) == Battle::NotABattle, "a secured sector keeps its own way out");
	battle.turnBased = true;
	CHECK(EvaluateCoopBattleStop(battle) == Battle::Wait, "a battle under way only waits for a quiet players' turn");
	battle.savable = true;
	CHECK(EvaluateCoopBattleStop(battle) == Battle::Save, "a quiet players' turn is saved");
	variant = battle; variant.deadlinePassed = true;
	CHECK(EvaluateCoopBattleStop(variant) == Battle::Save, "also when it comes at the last moment");
	for (const bool turnBased : {false, true})
	{
		battle.turnBased = turnBased; battle.savable = false;
		variant = battle; variant.deadlinePassed = true;
		CHECK(EvaluateCoopBattleStop(variant) == Battle::GiveUp, "the deadline ends the wait, in turns and in real time");
		for (const bool savable : {false, true})
		{
			variant = battle; variant.savable = savable; variant.forced = true;
			CHECK(EvaluateCoopBattleStop(variant) == Battle::NotABattle, "a second signal puts nothing off");
			variant.forced = false; variant.failed = true;
			CHECK(EvaluateCoopBattleStop(variant) == Battle::NotABattle, "a failed runtime saves no battle");
			variant.failed = false; variant.campaignEntered = false;
			CHECK(EvaluateCoopBattleStop(variant) == Battle::NotABattle, "before the campaign there is no battle to save");
		}
	}
	// ...and the other decision then stops the process at once.
	CoopSecuredSectorStopInput unsecured;
	unsecured.campaignEntered = unsecured.forced = true;
	CHECK(EvaluateCoopSecuredSectorStop(unsecured) == Step::StopNow, "a second signal in a battle stops at once");
	if (failures) return 1;
	std::printf("coop secured-sector stop tests passed\n");
	return 0;
}
