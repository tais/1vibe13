#ifndef COOP_CLIENT_SAYINGS_H
#define COOP_CLIENT_SAYINGS_H

#include <Multiplayer/CoopVehicles.h>

#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

// Which of the lines spoken on the map (page 1 of the chapter Vehicles) this client still
// has to play: each one once and in order. Those it finds when it arrives are over.
class CoopClientSayings
{
public:
	using Saying = CoopSession::CoopVehicleSaying;

	// The page as it is now; null while there is no session.
	void follow(const std::vector<Saying>* sayings)
	{
		if (!sayings)
		{
			known_ = false;
			waiting_.clear();
			return;
		}
		for (const Saying& one : *sayings)
			if (one.number > last_ || !known_)
			{
				last_ = one.number;
				if (known_) waiting_.push_back(one);
			}
		if (!known_ && sayings->empty()) last_ = 0;
		known_ = true;
	}
	// The next line, taken out.
	bool take(Saying& saying)
	{
		if (waiting_.empty()) return false;
		saying = std::move(waiting_.front());
		waiting_.pop_front();
		return true;
	}

private:
	std::deque<Saying> waiting_;
	std::uint32_t last_ = 0;
	bool known_ = false;
};

#endif
