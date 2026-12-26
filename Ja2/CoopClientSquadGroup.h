#ifndef COOP_CLIENT_SQUAD_GROUP_H
#define COOP_CLIENT_SQUAD_GROUP_H

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

// Which mercs stock's rubber band, = and the Shift and Alt clicks picked, and what the two
// mouse buttons do together. This player's own view: the server never hears of it. Knows
// no engine, so the rules are tested without one.

// Stock's SOLDIER_MULTI_SELECTED. One merc alone is no group: that is the selected merc.
class CoopClientSquadGroup
{
public:
	bool active() const noexcept { return mercs_.size() > 1; }
	bool has(const TacticalEntityId& merc) const noexcept
	{
		return std::find(mercs_.begin(), mercs_.end(), merc) != mercs_.end();
	}
	const std::vector<TacticalEntityId>& mercs() const noexcept { return mercs_; }
	void clear() noexcept { mercs_.clear(); }

	// The band's or ='s mercs; `keep` adds them to those picked before (Alt).
	void pick(const std::vector<TacticalEntityId>& found, bool keep)
	{
		if (!keep) mercs_.clear();
		for (const auto& merc : found) if (!has(merc)) mercs_.push_back(merc);
		if (!active()) clear();
	}
	// Shift+click on a face, Alt+click on a body: in or out, the selected merc along.
	void toggle(const TacticalEntityId& merc, const TacticalEntityId& selected)
	{
		if (!active()) mercs_ = {selected};
		const auto at = std::find(mercs_.begin(), mercs_.end(), merc);
		if (at != mercs_.end()) mercs_.erase(at);
		else mercs_.push_back(merc);
		if (!active()) clear();
	}
	// Whoever is gone or no longer this player's leaves the group; and the group ends when
	// somebody outside it is selected, as in stock.
	template <class Still>
	void refresh(const TacticalEntityId& selected, Still&& still)
	{
		mercs_.erase(std::remove_if(mercs_.begin(), mercs_.end(),
			[&](const TacticalEntityId& merc) { return !still(merc); }), mercs_.end());
		if (!active() || !has(selected)) clear();
	}
	// The selected merc first: they get the tile that was clicked.
	std::vector<TacticalEntityId> ordered(const TacticalEntityId& selected) const
	{
		std::vector<TacticalEntityId> mercs = mercs_;
		std::stable_partition(mercs.begin(), mercs.end(), [&](const TacticalEntityId& merc) { return merc == selected; });
		return mercs;
	}

private:
	std::vector<TacticalEntityId> mercs_;
};

// Stock's left button held in the move mode (Real Time Input.cpp): dragged it draws the
// band; a right click meanwhile sends the whole squad with the release, a second one soon
// after at a run, a later one not at all.
class CoopClientSquadMouse
{
public:
	enum class Release : std::uint8_t { Click, Band, WholeSquad, Nothing };
	static constexpr std::int32_t BandStarts = 10;
	static constexpr std::uint64_t RunWithin = 300;

	void press(std::int32_t x, std::int32_t y, bool ground) noexcept
	{
		*this = {};
		held_ = true;
		ground_ = ground;
		left_ = right_ = x;
		top_ = bottom_ = y;
	}
	void move(std::int32_t x, std::int32_t y) noexcept
	{
		if (!held_ || !ground_ || both_) return;
		right_ = x;
		bottom_ = y;
		const std::int32_t across = right_ - left_, down = bottom_ - top_;
		if (across > BandStarts || across < -BandStarts || down > BandStarts || down < -BandStarts) band_ = true;
	}
	// The right button while the left is held. False: an ordinary right click.
	bool rightPress(std::uint64_t now) noexcept
	{
		if (!held_) return false;
		band_ = false;
		if (!both_) squad_ = true;
		else if (squad_ && !run_ && now - rightAt_ <= RunWithin) run_ = true;
		else squad_ = !squad_, run_ = false;
		both_ = true;
		rightDown_ = true;
		rightAt_ = now;
		return true;
	}
	// True when the release belongs to such a click.
	bool rightRelease() noexcept { return std::exchange(rightDown_, false); }
	Release release() noexcept
	{
		const Release what = !held_ ? Release::Click : both_ ? (squad_ ? Release::WholeSquad : Release::Nothing) :
			band_ ? Release::Band : Release::Click;
		held_ = band_ = false;
		return what;
	}
	// Something else took the mouse.
	void drop() noexcept { *this = {}; }
	// The left button is up and its release went elsewhere (a box that opened meanwhile).
	void lost() noexcept { held_ = band_ = false; }

	bool held() const noexcept { return held_; }
	bool band() const noexcept { return band_; }
	bool wholeSquad() const noexcept { return held_ && squad_; }
	bool run() const noexcept { return run_; }
	std::int32_t startX() const noexcept { return left_; }
	std::int32_t startY() const noexcept { return top_; }
	std::int32_t endX() const noexcept { return right_; }
	std::int32_t endY() const noexcept { return bottom_; }
	bool inside(std::int32_t x, std::int32_t y) const noexcept
	{
		return x >= (std::min)(left_, right_) && x <= (std::max)(left_, right_) &&
			y >= (std::min)(top_, bottom_) && y <= (std::max)(top_, bottom_);
	}

private:
	std::int32_t left_ = 0, top_ = 0, right_ = 0, bottom_ = 0;
	std::uint64_t rightAt_ = 0;
	bool held_ = false, ground_ = false, band_ = false, both_ = false, rightDown_ = false, squad_ = false, run_ = false;
};

#endif
