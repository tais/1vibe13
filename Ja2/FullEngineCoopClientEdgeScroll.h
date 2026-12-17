#ifndef JA2_FULL_ENGINE_COOP_CLIENT_EDGE_SCROLL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_EDGE_SCROLL_H

#include <chrono>
#include <cstdint>

// Stock's mouse scrolling (renderworld.cpp, ScrollWorld): the mouse resting on
// a screen edge scrolls the view that way, a corner both ways. Stock waits its
// start timer first (STARTSCROLL, 200 ms) and then keeps scrolling while the
// mouse stays; here each step is the arrow keys' (10.4) every 80 ms. Leaving
// the edge, or anything that blocks scrolling, stops it, and a new edge
// starts the wait again. Pure, so it is unit-tested without the renderer.
enum FullEngineCoopClientScreenEdge : unsigned
{
	FullEngineCoopClientScreenEdgeUp = 1u,
	FullEngineCoopClientScreenEdgeDown = 2u,
	FullEngineCoopClientScreenEdgeLeft = 4u,
	FullEngineCoopClientScreenEdgeRight = 8u
};

// The screen edges the mouse sits on: stock's own test (the first and the last
// row and column of the screen, the bottom row over the panel).
inline unsigned FullEngineCoopClientMouseEdges(std::int32_t x, std::int32_t y, std::int32_t width,
	std::int32_t height) noexcept
{
	unsigned edges = 0;
	if (width <= 0 || height <= 0) return edges;
	if (y <= 0) edges |= FullEngineCoopClientScreenEdgeUp;
	if (y >= height - 1) edges |= FullEngineCoopClientScreenEdgeDown;
	if (x <= 0) edges |= FullEngineCoopClientScreenEdgeLeft;
	if (x >= width - 1) edges |= FullEngineCoopClientScreenEdgeRight;
	return edges;
}

class FullEngineCoopClientEdgeScroll
{
public:
	using Clock = std::chrono::steady_clock;
	static constexpr std::chrono::milliseconds StartDelay{200};
	static constexpr std::chrono::milliseconds StepInterval{80};

	// The edges to scroll toward this frame; 0 while waiting or stopped.
	unsigned update(unsigned edges, bool blocked, Clock::time_point now) noexcept
	{
		if (blocked || edges == 0)
		{
			held_ = 0;
			return 0;
		}
		if (edges != held_)
		{
			held_ = edges;
			next_ = now + StartDelay;
			return 0;
		}
		if (now < next_) return 0;
		next_ = now + StepInterval;
		return edges;
	}
	unsigned held() const noexcept { return held_; }

private:
	unsigned held_ = 0;
	Clock::time_point next_{};
};

#endif
