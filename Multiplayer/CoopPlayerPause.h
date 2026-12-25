#ifndef MULTIPLAYER_COOP_PLAYER_PAUSE_H
#define MULTIPLAYER_COOP_PLAYER_PAUSE_H

#include "CoopSessionProtocol.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <utility>

// The pause in a loaded sector, for both players at once. Either may pause and either may
// go on, so somebody who leaves while the game is paused holds nobody up. All of the
// server's own patience (deadlines, watchdogs, a lent merc) is measured on gameNow(),
// which stands still meanwhile.
namespace CoopSession
{
class CoopPlayerPause
{
public:
	using Clock = std::chrono::steady_clock;
	// Somebody waits for the game itself to go on, such as a player who came back and
	// whose mercs can only be handed over between two orders.
	static constexpr std::chrono::seconds HeldUpLimit{3};

	bool on() const noexcept { return on_; }
	std::uint32_t serial() const noexcept { return serial_; }
	const PeerIdentity& by() const noexcept { return by_; }
	const std::wstring& name() const noexcept { return name_; }

	// False when the game is paused already: that pause stands, and its name.
	bool begin(const PeerIdentity& player, std::wstring name, Clock::time_point now)
	{
		if (on_) return false;
		name_ = std::move(name);
		by_ = player;
		since_ = now;
		heldUp_ = {};
		++serial_;
		on_ = true;
		return true;
	}
	bool end(Clock::time_point now) noexcept
	{
		if (!on_) return false;
		on_ = false;
		lost_ += now - since_;
		return true;
	}
	// Called for as long as the pause holds somebody up; true once it did for too long.
	bool heldUp(Clock::time_point now) noexcept
	{
		if (!on_) return false;
		if (heldUp_ == Clock::time_point{}) heldUp_ = now;
		return now - heldUp_ >= HeldUpLimit;
	}
	void nobodyHeldUp() noexcept { heldUp_ = {}; }
	Clock::time_point gameNow(Clock::time_point now) const noexcept { return (on_ ? since_ : now) - lost_; }

private:
	bool on_ = false;
	std::uint32_t serial_ = 0;
	PeerIdentity by_{};
	std::wstring name_;
	Clock::time_point since_{};
	Clock::time_point heldUp_{};
	Clock::duration lost_{};
};
}

#endif
