#ifndef MULTIPLAYER_COOP_IDLE_WATCH_H
#define MULTIPLAYER_COOP_IDLE_WATCH_H

#include <chrono>
#include <cstdint>

namespace CoopSession
{
// How long something waits for a player who is here but sends nothing, before
// the other player may let it pass or take it over (the same minute as an
// unanswered talk's).
inline constexpr auto CoopIdlePlayerGrace = std::chrono::seconds(60);

// Times how long one thing (`subject`: an interrupt grant, the leadership of
// the time controls; 0: nothing) has waited for one player without anything
// new from that player (`activity`: any count that grows with what they send).
// Only the server keeps one; the clients read the outcome in its status.
class CoopIdleWatch
{
public:
	using Clock = std::chrono::steady_clock;
	void observe(std::uint64_t subject, std::uint64_t activity, Clock::time_point now) noexcept
	{
		if (subject == subject_ && activity == activity_) return;
		subject_ = subject;
		activity_ = activity;
		since_ = now;
	}
	bool idle(Clock::time_point now) const noexcept
	{
		return subject_ != 0 && now - since_ >= CoopIdlePlayerGrace;
	}
private:
	std::uint64_t subject_ = 0, activity_ = 0;
	Clock::time_point since_{};
};
}
#endif
