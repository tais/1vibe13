#pragma once

#include <chrono>

namespace CoopSession
{
// Reports, once, a condition that should clear on its own (a native queue
// draining) but has held for `limit`. It reports again only after the
// condition clears and holds for the limit once more. The dedicated server
// uses it to name stuck native work instead of letting it block every later
// checkpoint unnoticed.
class CoopStallWatch
{
public:
	using Clock = std::chrono::steady_clock;

	bool observe(bool held, Clock::time_point now, Clock::duration limit) noexcept
	{
		if (!held)
		{
			holding_ = false;
			reported_ = false;
			return false;
		}
		if (!holding_)
		{
			holding_ = true;
			since_ = now;
			return false;
		}
		if (reported_ || now - since_ < limit) return false;
		reported_ = true;
		return true;
	}

private:
	bool holding_ = false;
	bool reported_ = false;
	Clock::time_point since_{};
};
}
