#include "CoopIdleWatch.h"
#include <cstdio>

using namespace CoopSession;
using std::chrono::seconds;
namespace { int failures = 0; }
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

int main()
{
	CoopIdleWatch watch;
	const auto t0 = CoopIdleWatch::Clock::time_point{} + seconds(1000);
	CHECK(!watch.idle(t0), "nothing waits");
	watch.observe(0, 5, t0);
	CHECK(!watch.idle(t0 + seconds(500)), "nothing waits, however long");
	watch.observe(7, 5, t0);
	watch.observe(7, 5, t0 + seconds(59));
	CHECK(!watch.idle(t0 + seconds(59)), "a player gets the whole minute");
	CHECK(watch.idle(t0 + seconds(60)), "and not more");
	watch.observe(7, 6, t0 + seconds(70));
	CHECK(!watch.idle(t0 + seconds(70)) && !watch.idle(t0 + seconds(129)) && watch.idle(t0 + seconds(130)),
		"anything they send starts the minute again");
	watch.observe(8, 6, t0 + seconds(131));
	CHECK(!watch.idle(t0 + seconds(131)) && watch.idle(t0 + seconds(191)), "so does the next thing that waits");
	watch.observe(0, 6, t0 + seconds(192));
	CHECK(!watch.idle(t0 + seconds(400)), "it is over");
	watch.observe(8, 6, t0 + seconds(401));
	CHECK(!watch.idle(t0 + seconds(402)), "and waiting again takes a whole minute again");
	return failures ? 1 : 0;
}
