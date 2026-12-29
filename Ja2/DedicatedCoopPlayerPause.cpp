#include "DedicatedCoopPlayerPause.h"

#include "types.h"
#include "Timer Control.h"

#include <cstdio>
#include <utility>

namespace
{
using Clock = CoopSession::CoopPlayerPause::Clock;

CoopSession::CoopPlayerPause pause;
// What stopped JA2's clock before the players did keeps it stopped after them.
BOOLEAN clockWasPaused = FALSE;
}

bool DedicatedCoopPlayersPaused() noexcept
{
	return pause.on();
}

const CoopSession::CoopPlayerPause& DedicatedCoopPlayerPause() noexcept
{
	return pause;
}

bool BeginDedicatedCoopPlayerPause(const CoopSession::PeerIdentity& player, std::wstring name)
{
	if (!pause.begin(player, std::move(name), Clock::now())) return false;
	clockWasPaused = IsJA2ClockPaused();
	PauseTime(TRUE);
	std::printf(CoopSession::IsZero(player) ? "[dedicated] nobody is connected: the game stands still, pause %u\n"
		: "[dedicated] a player paused the game: pause %u\n", static_cast<unsigned>(pause.serial()));
	std::fflush(stdout);
	return true;
}

void EndDedicatedCoopPlayerPause(const char* why) noexcept
{
	if (!pause.end(Clock::now())) return;
	if (!clockWasPaused) PauseTime(FALSE);
	std::printf("[dedicated] the game goes on after pause %u: %s\n", static_cast<unsigned>(pause.serial()), why);
	std::fflush(stdout);
}

void DedicatedCoopPlayerPauseHoldsUp(bool somebody) noexcept
{
	if (!somebody) pause.nobodyHeldUp();
	else if (pause.heldUp(Clock::now())) EndDedicatedCoopPlayerPause("something waits for the running game");
}

std::chrono::steady_clock::time_point DedicatedCoopGameNow() noexcept
{
	return pause.gameNow(Clock::now());
}
