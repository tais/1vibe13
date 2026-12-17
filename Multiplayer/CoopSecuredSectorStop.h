#ifndef COOP_SECURED_SECTOR_STOP_H
#define COOP_SECURED_SECTOR_STOP_H

#include <cstdint>

namespace CoopSession
{
// A stop signal while the players stand in a secured (peaceful) sector would
// leave a loaded world, which no checkpoint may hold, and lose everything since
// the last map checkpoint. The server first takes the ordinary shared return to
// the map; the final checkpoint then keeps the sector's progress (the stock
// sector files hold its items and changes). A second signal, a lost encounter
// (hostiles back), a failure or the deadline stops at once with the last
// checkpoint, as before.
//
// On the map a merc may be saying a line, which no checkpoint may hold either.
// The line ends by itself in a few seconds, so the stop waits for it, up to a
// deadline of its own. The same goes for a box with a single button (the outcome
// of a battle, a lost sector, a scene to skip): it leaves nothing to decide, so
// the server presses it and waits until its consequences are in. A decision the
// players owe does not end by itself: that stop is immediate.
enum class CoopSecuredSectorStopStep : std::uint8_t { StopNow, BeginReturn, KeepReturning, WaitForLine };
struct CoopSecuredSectorStopInput
{
	bool forced = false;           // a second stop signal
	bool campaignEntered = false;
	bool failed = false;
	bool returnActive = false;     // this stop already began a return
	bool securedSector = false;    // peaceful play in a loaded, secured sector
	bool returning = false;        // unloading / draining / awaiting the map checkpoint
	bool strategicIdle = false;    // back on the map with its checkpoint committed
	bool deadlinePassed = false;
	bool talking = false;          // native dialogue is running or queued, and no decision is pending
	bool answering = false;        // a box with a single button is open, and the server has pressed it
	bool lineDeadlinePassed = false;
};
inline CoopSecuredSectorStopStep EvaluateCoopSecuredSectorStop(const CoopSecuredSectorStopInput& in) noexcept
{
	using Step = CoopSecuredSectorStopStep;
	if (in.forced || !in.campaignEntered || in.failed) return Step::StopNow;
	if (in.answering) return in.lineDeadlinePassed ? Step::StopNow : Step::WaitForLine;
	if (in.strategicIdle) return in.talking && !in.lineDeadlinePassed ? Step::WaitForLine : Step::StopNow;
	if (!in.returnActive) return in.securedSector || in.returning ? Step::BeginReturn : Step::StopNow;
	if (in.deadlinePassed) return Step::StopNow;
	return in.securedSector || in.returning ? Step::KeepReturning : Step::StopNow;
}

// A stop in a loaded sector that is not secured (Phase 8.5). A battle can be
// saved only at a quiet moment of the players' turn, so the server plays on until
// then. In real time there are no turns: stock drops a battle there after two
// turns without contact, and a fight may not have begun yet. With an enemy left
// the server then starts turn-based combat, as stock's own key for it does, once
// no attack, line or decision is under way. With none left the sector becomes
// secured a moment later, and the stop above takes over. A second signal, a
// failure or the deadline stops at once with the last checkpoint.
enum class CoopBattleStopStep : std::uint8_t { NotABattle, Begin, Wait, EnterCombat, Save, GiveUp };
struct CoopBattleStopInput
{
	bool forced = false;           // a second stop signal
	bool campaignEntered = false;
	bool failed = false;
	bool unsecuredSector = false;  // tactical play in a loaded sector, not (yet) secured
	bool active = false;           // this stop already waits
	bool turnBased = false;        // turn-based combat is on
	bool enemiesLeft = false;      // stock starts no combat without an enemy who can fight
	bool quiet = false;            // nothing but people on the move would hold a save up
	bool savable = false;          // the checkpoint's whole preflight passes
	bool deadlinePassed = false;
};
inline CoopBattleStopStep EvaluateCoopBattleStop(const CoopBattleStopInput& in) noexcept
{
	using Step = CoopBattleStopStep;
	if (in.forced || !in.campaignEntered || in.failed || !in.unsecuredSector) return Step::NotABattle;
	if (!in.active) return Step::Begin;
	if (in.savable) return Step::Save;
	if (in.deadlinePassed) return Step::GiveUp;
	return !in.turnBased && in.enemiesLeft && in.quiet ? Step::EnterCombat : Step::Wait;
}
}
#endif
