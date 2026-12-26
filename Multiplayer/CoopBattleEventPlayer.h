#ifndef MULTIPLAYER_COOP_BATTLE_EVENT_PLAYER_H
#define MULTIPLAYER_COOP_BATTLE_EVENT_PLAYER_H

#include "CoopBattleEvents.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

// The client's side of the battle events (CoopBattleEvents.h): which event is new, and
// when it is its turn. Every event comes out once, in the rhythm in which the server saw
// it, a moment later so that a slow message does not make it stumble. What is old when a
// computer comes in, or was held up for seconds, never comes out.
namespace CoopSession
{
class CoopBattleEventPlayer
{
public:
	static constexpr std::uint64_t DelayMs = 150;
	static constexpr std::uint64_t TooLateMs = 3000;
	static constexpr std::size_t MaximumWaiting = 4096;

	// The connection broke: the next head says where to begin.
	void clear() { *this = CoopBattleEventPlayer{}; }

	// Page 0. True when it is another world: every page is to be read again.
	bool head(const CoopBattleEventHead& head)
	{
		// Numbers only go up: a lower one is another server's.
		if (started_ && head.newest < newest_) clear();
		newest_ = head.newest;
		const bool first = !started_;
		if (!first && head.world == world_) return false;
		started_ = true;
		world_ = head.world;
		// Whoever comes in sees nothing old; whoever is there misses nothing new.
		floor_ = first ? head.newest : (std::max)(floor_, head.before);
		waiting_.clear();
		movers_.clear();
		return true;
	}
	bool started() const noexcept { return started_; }
	std::uint64_t world() const noexcept { return world_; }

	void page(const CoopBattleEventPage& page, std::uint64_t now)
	{
		if (!started_ || page.world != world_ || page.events.empty()) return;
		const std::size_t place = CoopBattleEventPageOf(page.events.front().number) - FirstCoopBattleEventPage;
		std::uint64_t& taken = taken_[place];
		const std::uint64_t from = (std::max)(floor_, taken);
		if (page.events.back().number <= from) return;
		keepTime(static_cast<std::int64_t>(now) - static_cast<std::int64_t>(page.time), now);
		for (const CoopBattleEvent& event : page.events)
		{
			if (event.number <= from) continue;
			std::deque<CoopBattleEvent>& queue = IsCoopBattleMover(event.kind) ? movers_ : waiting_;
			auto at = queue.end();
			while (at != queue.begin() && (at - 1)->number > event.number) --at;
			queue.insert(at, event);
			if (queue.size() > MaximumWaiting) queue.pop_front();
		}
		taken = page.events.back().number;
	}

	// The next event to show. What flies comes at once: its path has the times in it, and
	// the next point must be there before the last one is reached.
	bool take(std::uint64_t now, CoopBattleEvent& output)
	{
		if (!movers_.empty())
		{
			output = std::move(movers_.front());
			movers_.pop_front();
			return true;
		}
		const std::uint64_t shown = shownTime(now);
		while (!waiting_.empty() && waiting_.front().at <= shown)
		{
			output = std::move(waiting_.front());
			waiting_.pop_front();
			// The end of a sound is never too late: a turret would turn on and on.
			if (shown - output.at <= TooLateMs || output.kind == CoopBattleEventKind::SoundEnd) return true;
		}
		return false;
	}

	// The moment on the server's clock that this computer shows now.
	std::uint64_t shownTime(std::uint64_t now) const noexcept
	{
		const std::int64_t shown = static_cast<std::int64_t>(now) - lag_ - static_cast<std::int64_t>(DelayMs);
		return shown > 0 ? static_cast<std::uint64_t>(shown) : 0;
	}

private:
	// The lag is that of the fastest message, for the others were only held up. The two
	// clocks may drift, and a line may get slower for good.
	void keepTime(std::int64_t lag, std::uint64_t now) noexcept
	{
		if (!timed_)
		{
			timed_ = true;
			lag_ = lag;
			timedAt_ = now;
			return;
		}
		if (now > timedAt_ + 1000)
		{
			lag_ += static_cast<std::int64_t>((now - timedAt_) / 1000);
			timedAt_ = now;
		}
		if (lag <= lag_ + static_cast<std::int64_t>(DelayMs))
		{
			lag_ = (std::min)(lag_, lag);
			lateRun_ = 0;
			return;
		}
		lateLag_ = lateRun_ ? (std::min)(lateLag_, lag) : lag;
		if (++lateRun_ < 8) return;
		lag_ = lateLag_;
		lateRun_ = 0;
	}

	bool started_ = false;
	bool timed_ = false;
	std::uint64_t world_ = 0;
	std::uint64_t newest_ = 0;
	std::uint64_t floor_ = 0;
	std::array<std::uint64_t, CoopBattleEventPages> taken_{};
	std::deque<CoopBattleEvent> waiting_;
	std::deque<CoopBattleEvent> movers_;
	std::int64_t lag_ = 0;
	std::int64_t lateLag_ = 0;
	std::uint64_t timedAt_ = 0;
	unsigned lateRun_ = 0;
};

// The way of one bullet or thrown thing: points in time, a straight line between two.
class CoopBattlePath
{
public:
	static constexpr std::uint64_t LostMs = 1000;

	struct Point { std::uint64_t at = 0; float x = 0, y = 0, z = 0; };

	void add(const CoopBattleEvent& event)
	{
		if (!points_.empty() && (ended_ || event.at < points_.back().at)) return;
		points_.push_back({event.at, float(event.x), float(event.y), float(event.z)});
		if (points_.size() > 1024) points_.pop_front();
		ended_ = event.kind == CoopBattleEventKind::MoverEnd;
	}

	// Over: it has reached its end, or the server has said nothing more about it.
	bool over(std::uint64_t shown) const noexcept
	{
		return points_.empty() || (ended_ ? shown >= points_.back().at : shown > points_.back().at + LostMs);
	}
	// Where it is; false before it starts and once it is over.
	bool where(std::uint64_t shown, Point& output) const noexcept
	{
		if (points_.empty() || shown < points_.front().at || over(shown)) return false;
		std::size_t next = 1;
		while (next < points_.size() && points_[next].at <= shown) ++next;
		output = points_[next - 1];
		if (next < points_.size())
		{
			const Point& to = points_[next];
			const float part = float(shown - output.at) / float(to.at - output.at);
			output.x += (to.x - output.x) * part;
			output.y += (to.y - output.y) * part;
			output.z += (to.z - output.z) * part;
		}
		output.at = shown;
		return true;
	}
	const Point* first() const noexcept { return points_.empty() ? nullptr : &points_.front(); }

private:
	std::deque<Point> points_;
	bool ended_ = false;
};
}

#endif
