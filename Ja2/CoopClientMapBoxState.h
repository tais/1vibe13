#ifndef JA2_COOP_CLIENT_MAP_BOX_STATE_H
#define JA2_COOP_CLIENT_MAP_BOX_STATE_H

#include <Multiplayer/CoopMapBoxes.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

// What the co-op client remembers about the map's boxes (Multiplayer/CoopMapBoxes.h) and
// the sums behind stock's pre-battle panel: pure, so the tests can run it without a
// screen. Ja2/CoopClientMapBoxes.cpp draws it and reads the mouse and the keys.
namespace CoopClientMapBoxes
{
struct Sector
{
	std::uint8_t x = 0, y = 0;
	bool valid() const noexcept { return CoopSession::ValidCoopMapSector(x, y); }
	friend bool operator==(const Sector& left, const Sector& right) noexcept { return left.x == right.x && left.y == right.y; }
};

// The OK boxes that only tell something, in the order they came: the server's, each once,
// and the client's own ("%s isn't tired."). Whoever joins or comes back starts at the
// newest: what was told before stands in the message list.
class Notices
{
public:
	// How long a sector somebody talks about flashes.
	static constexpr std::uint64_t PointingMs = 6000;
	static constexpr std::size_t MostBoxes = 16;
	// `number` tells one box from the next, also when one goes that nobody closed.
	struct Box { std::wstring text; Sector sector; bool battle = false; std::uint32_t number = 0; };

	// The connection broke, or there is no campaign: no page.
	void lost() noexcept { known_ = false; }
	void follow(std::uint64_t session, const std::vector<CoopSession::CoopMapNotice>& page, std::uint64_t nowMs)
	{
		using Kind = CoopSession::CoopMapNoticeKind;
		if (session != session_)
		{
			const std::uint32_t given = given_;
			*this = {};
			given_ = given;
			session_ = session;
		}
		const std::uint32_t newest = page.empty() ? 0 : page.back().number;
		losses_.clear();
		for (const CoopSession::CoopMapNotice& notice : page)
		{
			if (notice.kind == Kind::SectorLost) losses_.push_back(notice);
			if (!known_ || notice.number <= seen_) continue;
			if (notice.kind == Kind::Box) add(notice.text, {notice.x, notice.y}, false);
			else if (notice.kind == Kind::Locator)
			{
				pointed_ = {notice.x, notice.y};
				pointedUntil_ = nowMs + PointingMs;
			}
		}
		seen_ = known_ ? (std::max)(seen_, newest) : newest;
		known_ = true;
	}
	// The client's own word about what the player just tried.
	void tell(std::wstring text)
	{
		if (!text.empty()) add(std::move(text), {}, false);
	}

	// Stock tells about a bloodcat ambush before the pre-battle panel comes up. The battle
	// on the map now, once each, and 0 when there is none: a box about another one goes.
	void battle(std::uint64_t id, std::wstring words)
	{
		if (id == battle_) return;
		battle_ = id;
		boxes_.erase(std::remove_if(boxes_.begin(), boxes_.end(), [](const Box& box) { return box.battle; }), boxes_.end());
		if (id && !words.empty()) add(std::move(words), {}, true);
	}
	bool holdsBattle() const noexcept
	{
		return std::any_of(boxes_.begin(), boxes_.end(), [](const Box& box) { return box.battle; });
	}

	const Box* box() const noexcept { return boxes_.empty() ? nullptr : &boxes_.front(); }
	void close() noexcept { if (!boxes_.empty()) boxes_.pop_front(); }
	// Stock's words for a sector the campaign's notice says is lost; null when none came.
	const wchar_t* lossWords(Sector sector) const noexcept
	{
		for (auto at = losses_.rbegin(); at != losses_.rend(); ++at)
			if (at->x == sector.x && at->y == sector.y) return at->text.c_str();
		return nullptr;
	}
	// The sector somebody talks about just now; not valid when nobody does.
	Sector pointed(std::uint64_t nowMs) const noexcept { return nowMs < pointedUntil_ ? pointed_ : Sector{}; }

private:
	void add(std::wstring text, Sector sector, bool battle)
	{
		// The same words twice in a row are one box: the player has not read the first yet.
		if (!boxes_.empty() && boxes_.back().text == text)
		{
			boxes_.back().battle = boxes_.back().battle || battle;
			return;
		}
		Box box;
		box.text = std::move(text);
		box.sector = sector;
		box.battle = battle;
		box.number = given_ + 1;
		boxes_.push_back(std::move(box));
		++given_;
		if (boxes_.size() > MostBoxes) boxes_.pop_front();
	}

	std::uint64_t session_ = 0, battle_ = 0;
	bool known_ = false;
	std::uint32_t seen_ = 0, given_ = 0;
	std::deque<Box> boxes_;
	std::vector<CoopSession::CoopMapNotice> losses_;
	Sector pointed_;
	std::uint64_t pointedUntil_ = 0;
};

// A box whose answer went to the server: it is down as stock's is after a click, and
// comes back when the answer did not count.
class Answered
{
public:
	void sent(std::uint32_t number) noexcept { number_ = number; }
	void again() noexcept { number_ = 0; }
	bool down(std::uint32_t number) const noexcept { return number_ && number_ == number; }
private:
	std::uint32_t number_ = 0;
};

// The buttons of the gear box from left to right, as stock's box has them: the sector the
// merc is in and the drop-off, or OK alone, and Rehire behind them.
struct GearButtons
{
	std::array<CoopSession::CoopMapGearChoice, 3> choice{};
	std::size_t count = 0;
};
inline GearButtons GearButtonsOf(const CoopSession::CoopMapGearQuestion& gear) noexcept
{
	using Choice = CoopSession::CoopMapGearChoice;
	GearButtons buttons;
	buttons.choice[buttons.count++] = Choice::Here;
	if (gear.choice()) buttons.choice[buttons.count++] = Choice::DropOff;
	if (gear.rehire) buttons.choice[buttons.count++] = Choice::Rehire;
	return buttons;
}
// What a pressed button tells the server: the place it named, and not only which it was.
inline CoopSession::CoopMapGearAnswer GearAnswerOf(const CoopSession::CoopMapGearQuestion& gear, std::size_t button)
{
	using Choice = CoopSession::CoopMapGearChoice;
	const GearButtons buttons = GearButtonsOf(gear);
	CoopSession::CoopMapGearAnswer answer;
	answer.question = gear.question;
	answer.choice = button < buttons.count ? buttons.choice[button] : Choice::Here;
	if (answer.choice != Choice::Rehire) answer.place = answer.choice == Choice::DropOff ? gear.dropOff : gear.here;
	return answer;
}

// Stock opens the contract menu by itself for a merc whose time is up, once for each, and
// again for one the player chose to keep after all (the gear box's Rehire).
class ContractEnds
{
public:
	// The next merc whose menu has not been opened yet, of those this client's list knows.
	template <class Known>
	TacticalEntityId next(const std::vector<TacticalEntityId>& ended, Known known)
	{
		if (wanted_.valid() && known(wanted_)) return wanted_;
		opened_.erase(std::remove_if(opened_.begin(), opened_.end(), [&](const TacticalEntityId& merc) {
			return std::find(ended.begin(), ended.end(), merc) == ended.end();
		}), opened_.end());
		for (const TacticalEntityId& merc : ended)
			if (std::find(opened_.begin(), opened_.end(), merc) == opened_.end() && known(merc)) return merc;
		return {};
	}
	void want(const TacticalEntityId& merc) noexcept { wanted_ = merc; }
	void opened(const TacticalEntityId& merc)
	{
		if (wanted_ == merc) wanted_ = {};
		opened_.push_back(merc);
	}
	void reset() noexcept
	{
		opened_.clear();
		wanted_ = {};
	}
private:
	std::vector<TacticalEntityId> opened_;
	TacticalEntityId wanted_{};
};

// The pre-battle panel's list: Page Up and Page Down go one list height at a time, as
// far as there is something to see (ScrollPreBattleInterface).
class ListScroll
{
public:
	void begin(std::uint64_t battle) noexcept
	{
		if (battle == battle_) return;
		battle_ = battle;
		offset_ = 0;
	}
	void page(bool up, std::int32_t wanted, std::int32_t allowed) noexcept
	{
		if (wanted <= allowed) return;
		offset_ = up ? (std::max)(0, offset_ - allowed) : (std::min)(offset_ + allowed, wanted - allowed);
	}
	// The list may have become shorter since.
	std::int32_t offset(std::int32_t wanted, std::int32_t allowed) const noexcept
	{
		return (std::max)(0, (std::min)(offset_, wanted - allowed));
	}
private:
	std::uint64_t battle_ = 0;
	std::int32_t offset_ = 0;
};

struct Rect { std::int32_t x = 0, y = 0, width = 0, height = 0; };

// Stock lets the panel grow out of the battle's sector into its place in a second, first
// slowly and then fast (DoTransitionFromMapscreenToPreBattleInterface).
class Opening
{
public:
	static constexpr std::uint64_t Milliseconds = 1000;
	// Once for each battle; false when it was begun before.
	bool begin(std::uint64_t battle, std::uint64_t nowMs) noexcept
	{
		if (battle == battle_) return false;
		battle_ = battle;
		started_ = nowMs;
		return true;
	}
	void forget() noexcept { battle_ = 0; }
	bool running(std::uint64_t nowMs) const noexcept { return battle_ && Percent(nowMs - started_) < 100; }
	static std::int32_t Percent(std::uint64_t elapsedMs) noexcept
	{
		const auto percent = static_cast<std::int32_t>((std::min)(elapsedMs * 100 / Milliseconds, std::uint64_t(100)));
		const std::int32_t factor = (percent - 50) * 2;
		return percent < 50 ? static_cast<std::int32_t>(static_cast<std::uint32_t>(percent + percent * factor * 0.01 + 0.5))
			: static_cast<std::int32_t>(static_cast<std::uint32_t>(percent + (100 - percent) * factor * 0.01 + 0.05));
	}
	// Where the panel stands at this moment, growing from the sector's centre.
	Rect at(std::uint64_t nowMs, std::int32_t fromX, std::int32_t fromY, const Rect& place) const noexcept
	{
		const std::int32_t percent = Percent(nowMs - started_);
		Rect now;
		now.x = fromX + (place.x - fromX) * percent / 100;
		now.y = fromY + (place.y - fromY) * percent / 100;
		now.width = (std::max)(place.width * percent / 100, 1);
		now.height = (std::max)(place.height * percent / 100, 1);
		return now;
	}
private:
	std::uint64_t battle_ = 0, started_ = 0;
};

// The ways out of the battle's sector that Retreat would take, each once: stock's arrow
// pictures, 0 north, 1 east, 2 south and 3 west.
inline std::array<bool, 4> RetreatWays(const std::vector<CoopSession::CoopMapRetreat>& ways, Sector battle) noexcept
{
	std::array<bool, 4> out{};
	for (const CoopSession::CoopMapRetreat& way : ways)
		if (way.x == battle.x && way.y == battle.y && CoopSession::ValidCoopMapRetreat(way))
			out[way.fromY < way.y ? 0 : way.fromX > way.x ? 1 : way.fromY > way.y ? 2 : 3] = true;
	return out;
}

// Where stock puts such an arrow, from the sector's top left corner. Beside the middle
// when somebody comes in on the same side, so the two do not cover each other.
struct Point { std::int32_t x = 0, y = 0; };
inline Point RetreatArrowPlace(int way, std::int32_t gridWidth, std::int32_t gridHeight, std::int32_t arrowWidth,
	std::int32_t arrowHeight, bool entering) noexcept
{
	Point place;
	if (way % 2 == 0)
	{
		place.x = gridWidth / 2 + (entering ? (way == 0 ? 1 : -(arrowWidth + 1)) : -(arrowWidth / 2));
		place.y = way == 0 ? -arrowHeight : gridHeight;
	}
	else
	{
		place.x = way == 1 ? gridWidth : -arrowWidth;
		place.y = gridHeight / 2 + (entering ? (way == 1 ? 1 : -(arrowHeight + 1)) : -(arrowHeight / 2));
	}
	return place;
}

// Stock's update box: two mercs in a row, four from five mercs on (DisplaySoldierUpdateBox).
struct UpdateLayout
{
	static constexpr std::int32_t BlockWidth = 70, BlockHeight = 49;
	std::int32_t columns = 2, rows = 1, x = 0, y = 0, width = 0, height = 0;
	bool fourWide() const noexcept { return columns == 4; }
	std::int32_t buttonX(int button) const noexcept { return x + (fourWide() ? BlockWidth : 0) + button * BlockWidth; }
	std::int32_t buttonY() const noexcept { return y + height - 18; }
};
inline UpdateLayout LayoutUpdate(std::size_t mercs, std::int32_t centreX, std::int32_t centreY) noexcept
{
	UpdateLayout box;
	const auto count = static_cast<std::int32_t>(mercs);
	box.columns = count > 4 ? 4 : 2;
	box.rows = (std::max)(1, (count + box.columns - 1) / box.columns);
	box.width = box.columns * UpdateLayout::BlockWidth;
	box.height = (box.rows + 1) * UpdateLayout::BlockHeight;
	box.x = centreX - box.width / 2;
	box.y = centreY - box.height / 2;
	return box;
}
}

#endif
