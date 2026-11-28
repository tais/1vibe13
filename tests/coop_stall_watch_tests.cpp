#include "Multiplayer/CoopStallWatch.h"

#include <cstdio>

namespace
{
int failures = 0;

void Check(bool condition, const char* label)
{
	if (!condition)
	{
		std::fprintf(stderr, "FAIL: %s\n", label);
		++failures;
	}
}
}

int main()
{
	using CoopSession::CoopStallWatch;
	using std::chrono::seconds;
	const auto t0 = CoopStallWatch::Clock::time_point{} + std::chrono::hours(1);
	const auto limit = seconds(60);
	CoopStallWatch watch;
	Check(!watch.observe(false, t0, limit), "a clear condition is never reported");
	Check(!watch.observe(true, t0, limit), "a fresh hold is not a stall");
	Check(!watch.observe(true, t0 + seconds(59), limit), "a hold shorter than the limit is not a stall");
	Check(watch.observe(true, t0 + seconds(60), limit), "a hold of the full limit is reported");
	Check(!watch.observe(true, t0 + seconds(600), limit), "one stall is reported once");
	Check(!watch.observe(false, t0 + seconds(601), limit), "clearing reports nothing");
	Check(!watch.observe(true, t0 + seconds(602), limit) &&
		!watch.observe(true, t0 + seconds(661), limit), "a new hold starts a new limit");
	Check(watch.observe(true, t0 + seconds(662), limit), "the new stall is reported");
	if (failures == 0) std::puts("coop stall watch: all checks passed");
	return failures == 0 ? 0 : 1;
}
