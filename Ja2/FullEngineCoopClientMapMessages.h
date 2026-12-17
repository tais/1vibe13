#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_MESSAGES_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_MESSAGES_H

#include <algorithm>
#include <cstddef>
#include <cstdint>

// Stock's map-screen message list (Utils/Message.cpp, Map Screen Interface
// Bottom.cpp) over the client's message history: the top row shown, and what
// the arrows, the slider bar, the wheel and the keys do to it. The list counts
// rows, oldest first: stock wraps each message into rows before it lists them.
// Pure, so it is unit-tested.
class FullEngineCoopClientMapMessages
{
public:
	// Follows the history every frame. A new message moves the list to its
	// end, as stock's MoveToEndOfMapScreenMessageList does for each one; a new
	// session starts over.
	void observe(std::uint64_t session, std::uint64_t lastSequence, std::size_t rows, std::size_t shown) noexcept
	{
		if (session != session_) { session_ = session; last_ = 0; }
		rows_ = rows;
		shown_ = shown;
		if (lastSequence != last_) { last_ = lastSequence; first_ = end(); }
		first_ = (std::min)(first_, end());
	}
	std::size_t first() const noexcept { return first_; }
	std::size_t rows() const noexcept { return rows_; }
	// The rows shown from first(): at most the list's height.
	std::size_t count() const noexcept { return (std::min)(shown_, rows_ - first_); }
	bool scrolls() const noexcept { return rows_ > shown_; }
	// EnableDisableMessageScrollButtonsAndRegions.
	bool upEnabled() const noexcept { return scrolls() && first_ > 0; }
	bool downEnabled() const noexcept { return scrolls() && first_ + shown_ < rows_; }
	// MapScreenMsgScrollUp / MapScreenMsgScrollDown: only as far as the list goes.
	void up(std::size_t lines) noexcept { first_ -= (std::min)(lines, first_); }
	void down(std::size_t lines) noexcept { first_ = (std::min)(first_ + lines, end()); }
	// Stock's Home and End.
	void top() noexcept { first_ = 0; }
	void bottom() noexcept { first_ = end(); }
	// DisplayScrollBarSlider: the slider's offset down a bar whose free run is
	// `range` pixels (its height less the slider's), or -1: no slider.
	std::int32_t sliderOffset(std::int32_t range) const noexcept
	{
		if (!scrolls() || range < 0) return -1;
		return static_cast<std::int32_t>(static_cast<std::int64_t>(range) * static_cast<std::int64_t>(first_) /
			static_cast<std::int64_t>(rows_ - shown_));
	}
	// MapScreenMessageScrollBarCallBack: a press `offset` pixels down a bar
	// `height` tall holding a `slider`-pixel slider. The top or bottom half a
	// slider jumps to an end; elsewhere the row whose slider would sit centred
	// under the press, rounding halves up.
	void barAt(std::int32_t offset, std::int32_t height, std::int32_t slider) noexcept
	{
		const std::int32_t range = height - slider;
		if (!scrolls() || offset < 0 || offset >= height || range <= 0) return;
		if (offset < slider / 2) first_ = 0;
		else if (offset >= height - slider / 2) first_ = end();
		else
		{
			const std::int64_t desired = offset - slider / 2;
			first_ = static_cast<std::size_t>((desired * static_cast<std::int64_t>(end()) + range / 2) / range);
			first_ = (std::min)(first_, end());
		}
	}

private:
	std::size_t end() const noexcept { return rows_ > shown_ ? rows_ - shown_ : 0; }

	std::uint64_t session_ = 0, last_ = 0;
	std::size_t rows_ = 0, shown_ = 0, first_ = 0;
};

#endif
