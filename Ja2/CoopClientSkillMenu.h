#ifndef COOP_CLIENT_SKILL_MENU_H
#define COOP_CLIENT_SKILL_MENU_H

#include <Multiplayer/CoopSkills.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

// Stock's skills menu (Tactical/SkillMenu.cpp) as a stack of boxes, one opening from a line
// of the one before it. It knows no screen: lines in, a click on a line in, an order out.
namespace CoopClientSkills
{
struct MenuWords
{
	std::array<const wchar_t*, static_cast<std::size_t>(CoopSession::CoopSkillList::Count)> lists{}; // gzMercSkillTextNew
	const wchar_t* const* skills = nullptr;  // pTraitSkillsMenuStrings, one for each skill
	const wchar_t* militia = nullptr;        // pSkillMenuStrings
	const wchar_t* otherSquads = nullptr;
	const wchar_t* cancel = nullptr;
	const wchar_t* someMilitia = nullptr;    // one %d
	const wchar_t* allMilitia = nullptr;
	const wchar_t* corpse = nullptr;         // one %s
	const wchar_t* const* directions = nullptr;             // by the direction of a structure
	std::wstring (*structure)(std::uint16_t line) = nullptr; // what can be moved, by stock's table
};

// `format` with its one %s or %d filled in.
inline std::wstring FillOne(const wchar_t* format, const std::wstring& value)
{
	std::wstring text;
	bool filled = false;
	for (const wchar_t* at = format; at && *at; ++at)
	{
		if (!filled && at[0] == L'%' && (at[1] == L's' || at[1] == L'd'))
		{
			text += value;
			filled = true;
			++at;
		}
		else text += *at;
	}
	return text;
}

enum class Step : std::uint8_t { Lists, Skills, ArtillerySector, ArtilleryTeam, MilitiaSector, MilitiaNumber, Drag };

struct Box
{
	Step step = Step::Lists;
	std::vector<std::wstring> lines; // the last one is Cancel
	std::uint64_t shaded = 0;        // a bit for each line that cannot be chosen
	std::vector<std::int32_t> values; // what the line stands for
};

enum class Chosen : std::uint8_t
{
	Nothing,  // a grey line
	Opened,   // the next box
	Closed,   // Cancel: the last box is gone
	Use,      // the menu is done: send `use`
	Bandage,  // the menu is done: the player's own Alt+A
	Recruit   // the menu is done: stock's box about the ways to win somebody over
};

class Menu
{
public:
	void open(const CoopSession::CoopSkillMenu& page, const MenuWords& words)
	{
		page_ = page;
		words_ = words;
		boxes_.clear();
		use_ = {};
		use_.look = page.look;
		Box box;
		box.step = Step::Lists;
		for (std::size_t i = 0; i < words_.lists.size(); ++i)
			add(box, words_.lists[i], static_cast<std::int32_t>(i), page_.may(static_cast<CoopSession::CoopSkillList>(i)));
		push(std::move(box));
	}
	void close() noexcept { boxes_.clear(); }
	bool up() const noexcept { return !boxes_.empty(); }
	const std::vector<Box>& boxes() const noexcept { return boxes_; }
	const CoopSession::CoopSkillMenu& page() const noexcept { return page_; }
	const CoopSession::CoopSkillUse& use() const noexcept { return use_; }
	void closeLast() noexcept { if (!boxes_.empty()) boxes_.pop_back(); }

	// The skill of a line of the box with skills; Count for any other line.
	CoopSession::CoopSkill skillAt(std::size_t box, std::int32_t line) const noexcept
	{
		return box < boxes_.size() && boxes_[box].step == Step::Skills && line >= 0 &&
			static_cast<std::size_t>(line) + 1 < boxes_[box].values.size()
			? static_cast<CoopSession::CoopSkill>(boxes_[box].values[static_cast<std::size_t>(line)]) : CoopSession::CoopSkill::Count;
	}
	// Stock shows how far a merc sees as a spotter with the box of the various skills, and
	// where the shells go with the two about artillery.
	bool showsSpotterRange() const noexcept
	{
		return std::any_of(boxes_.begin(), boxes_.end(), [](const Box& box) { return box.step == Step::Skills; }) &&
			list_ == CoopSession::CoopSkillList::Various;
	}
	bool showsTarget() const noexcept
	{
		return showsSpotterRange() || std::any_of(boxes_.begin(), boxes_.end(), [](const Box& box) {
			return box.step == Step::ArtillerySector || box.step == Step::ArtilleryTeam;
		});
	}

	// A click on a line of the last box; stock's screen mask lies over the others.
	Chosen choose(std::int32_t line)
	{
		using namespace CoopSession;
		if (boxes_.empty() || line < 0) return Chosen::Nothing;
		const Box& box = boxes_.back();
		const std::size_t at = static_cast<std::size_t>(line);
		if (at >= box.lines.size() || ((box.shaded >> at) & 1u)) return Chosen::Nothing;
		if (at + 1 == box.lines.size())
		{
			closeLast();
			return Chosen::Closed;
		}
		const std::int32_t value = box.values[at];
		switch (box.step)
		{
			case Step::Lists:
				list_ = static_cast<CoopSkillList>(value);
				if (list_ == CoopSkillList::Bandage) return finish(Chosen::Bandage);
				openSkills();
				return Chosen::Opened;
			case Step::Skills:
				// Nothing stays of a box that was closed again.
				use_ = {};
				use_.look = page_.look;
				use_.skill = static_cast<CoopSkill>(value);
				switch (use_.skill)
				{
					case CoopSkill::Artillery: openArtillery(); return Chosen::Opened;
					case CoopSkill::Reinforcements: openMilitia(); return Chosen::Opened;
					case CoopSkill::Drag: openDrags(); return Chosen::Opened;
					case CoopSkill::Recruit: return finish(Chosen::Recruit);
					default: return finish(Chosen::Use);
				}
			case Step::ArtillerySector:
			{
				const CoopSkillArtillery& row = page_.artillery[static_cast<std::size_t>(value)];
				use_.x = row.x;
				use_.y = row.y;
				Box team;
				team.step = Step::ArtilleryTeam;
				add(team, words_.militia, 1, row.militia);
				add(team, words_.otherSquads, 0, row.mercs);
				push(std::move(team));
				return Chosen::Opened;
			}
			case Step::ArtilleryTeam:
				use_.number = static_cast<std::uint8_t>(value);
				return finish(Chosen::Use);
			case Step::MilitiaSector:
				openNumbers(page_.reinforcements[static_cast<std::size_t>(value)]);
				return Chosen::Opened;
			case Step::MilitiaNumber:
				use_.number = static_cast<std::uint8_t>(value);
				return finish(Chosen::Use);
			case Step::Drag:
			{
				const CoopSkillDrag& row = page_.drags[static_cast<std::size_t>(value)];
				use_.drag = row.kind;
				use_.what = row.what;
				return finish(Chosen::Use);
			}
		}
		return Chosen::Nothing;
	}

	// Recruit, once its own box has asked which way.
	CoopSession::CoopSkillUse recruit(std::uint8_t approach) const noexcept
	{
		CoopSession::CoopSkillUse use;
		use.look = page_.look;
		use.skill = CoopSession::CoopSkill::Recruit;
		use.number = approach;
		return use;
	}

private:
	static void add(Box& box, const wchar_t* text, std::int32_t value, bool may) { add(box, std::wstring(text ? text : L""), value, may); }
	static void add(Box& box, std::wstring text, std::int32_t value, bool may)
	{
		if (box.lines.size() >= 62) return; // a bit for each line, and Cancel
		if (!may) box.shaded |= std::uint64_t{1} << box.lines.size();
		box.lines.push_back(std::move(text));
		box.values.push_back(value);
	}
	void push(Box box)
	{
		add(box, words_.cancel, -1, true);
		boxes_.push_back(std::move(box));
	}
	Chosen finish(Chosen result) noexcept
	{
		boxes_.clear();
		return result;
	}
	static std::wstring sector(std::uint8_t x, std::uint8_t y)
	{
		return std::wstring(1, static_cast<wchar_t>(L'A' + y - 1)) + std::to_wstring(unsigned(x));
	}
	void openSkills()
	{
		using namespace CoopSession;
		Box box;
		box.step = Step::Skills;
		for (auto skill = static_cast<std::uint8_t>(FirstOfCoopSkillList(list_)); skill < static_cast<std::uint8_t>(EndOfCoopSkillList(list_)); ++skill)
			add(box, words_.skills ? words_.skills[skill] : nullptr, skill, page_.may(static_cast<CoopSkill>(skill)));
		push(std::move(box));
	}
	void openArtillery()
	{
		Box box;
		box.step = Step::ArtillerySector;
		for (std::size_t i = 0; i < page_.artillery.size(); ++i)
			add(box, sector(page_.artillery[i].x, page_.artillery[i].y), static_cast<std::int32_t>(i),
				page_.artillery[i].militia || page_.artillery[i].mercs);
		push(std::move(box));
	}
	void openMilitia()
	{
		Box box;
		box.step = Step::MilitiaSector;
		for (std::size_t i = 0; i < page_.reinforcements.size(); ++i)
			add(box, sector(page_.reinforcements[i].x, page_.reinforcements[i].y), static_cast<std::int32_t>(i), page_.reinforcements[i].may);
		push(std::move(box));
	}
	// Stock makes lines for 20 and 30 too, and never adds them to its box.
	void openNumbers(const CoopSession::CoopSkillReinforcement& from)
	{
		use_.x = from.x;
		use_.y = from.y;
		Box box;
		box.step = Step::MilitiaNumber;
		for (const std::int32_t number : {5, 10, 15, 40})
			add(box, FillOne(words_.someMilitia, std::to_wstring(number)), number, from.militia >= number);
		add(box, words_.allMilitia, from.militia, from.militia > 0);
		push(std::move(box));
	}
	void openDrags()
	{
		using namespace CoopSession;
		Box box;
		box.step = Step::Drag;
		for (std::size_t i = 0; i < page_.drags.size(); ++i)
		{
			const CoopSkillDrag& row = page_.drags[i];
			std::wstring text = row.kind == CoopDragKind::Corpse ? FillOne(words_.corpse, row.name) : row.name;
			if (row.kind == CoopDragKind::Structure)
				text = (words_.structure ? words_.structure(row.structure) : std::wstring()) + L" (" +
					(words_.directions && words_.directions[row.direction] ? words_.directions[row.direction] : L"") + L")";
			add(box, std::move(text), static_cast<std::int32_t>(i), true);
		}
		push(std::move(box));
	}

	CoopSession::CoopSkillMenu page_;
	MenuWords words_;
	std::vector<Box> boxes_;
	CoopSession::CoopSkillList list_ = CoopSession::CoopSkillList::Count;
	CoopSession::CoopSkillUse use_;
};

// Stock's drop-down list in a message box (Laptop/DropDown.cpp). Closed, its arrow opens it;
// open, the line under the mouse is the chosen one, a click on it takes it, the two arrows go
// up and down, and a click anywhere else closes it.
class Drop
{
public:
	static constexpr std::int32_t Shown = 8, Header = 24, Arrow = 22; // DROPDOWN_REGIONS, DEF_SCROLL_ARROW_HEIGHT, musArrowWidth

	void set(std::vector<std::wstring> lines, std::int32_t chosen)
	{
		lines_ = std::move(lines);
		open_ = false;
		chosen_ = (std::max)(0, (std::min)(chosen, count() - 1));
		first_ = 0;
		follow();
	}
	// Where the box stands now; the width is that of its text part.
	void place(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t fontHeight) noexcept
	{
		x_ = x; y_ = y; width_ = width;
		step_ = fontHeight + 4;
	}
	const std::vector<std::wstring>& lines() const noexcept { return lines_; }
	std::int32_t count() const noexcept { return static_cast<std::int32_t>(lines_.size()); }
	std::int32_t chosen() const noexcept { return chosen_; }
	std::int32_t first() const noexcept { return first_; }
	std::int32_t shown() const noexcept { return (std::min)(count(), Shown); }
	bool open() const noexcept { return open_; }
	void close() noexcept { open_ = false; }
	std::int32_t x() const noexcept { return x_; }
	std::int32_t y() const noexcept { return y_; }
	std::int32_t width() const noexcept { return width_; }
	std::int32_t step() const noexcept { return step_; }
	std::int32_t areaHeight() const noexcept { return shown() * step_; }

	// The line of the open list at this point; -1 beside it.
	std::int32_t lineAt(std::int32_t x, std::int32_t y) const noexcept
	{
		if (!open_ || !step_ || x < x_ || x >= x_ + width_ - 6) return -1;
		const std::int32_t from = y - (y_ + Header) + 3;
		if (from < 0 || from / step_ >= shown()) return -1;
		return first_ + from / step_;
	}
	// True when another line is the chosen one now.
	bool hover(std::int32_t x, std::int32_t y) noexcept
	{
		const std::int32_t line = lineAt(x, y);
		if (line < 0 || line == chosen_) return false;
		chosen_ = line;
		return true;
	}
	// True when the click was the list's, or closed it.
	bool click(std::int32_t x, std::int32_t y) noexcept
	{
		const bool arrows = x >= x_ + width_ && x < x_ + width_ + Arrow;
		if (!open_)
		{
			if (!count() || !arrows || y < y_ || y >= y_ + Header) return false;
			open_ = true;
			follow();
			return true;
		}
		if (arrows && y >= y_ && y < y_ + Header) chosen_ = (std::max)(0, chosen_ - 1);
		else if (arrows && y >= y_ + areaHeight() + 2 && y < y_ + areaHeight() + 2 + Header)
			chosen_ = (std::min)(count() - 1, chosen_ + 1);
		else
		{
			(void)hover(x, y);
			open_ = false;
			return true;
		}
		follow();
		return true;
	}

private:
	void follow() noexcept
	{
		if (chosen_ < first_) first_ = chosen_;
		if (chosen_ >= first_ + shown()) first_ = chosen_ - shown() + 1;
		first_ = (std::max)(0, (std::min)(first_, count() - shown()));
	}

	std::vector<std::wstring> lines_;
	std::int32_t chosen_ = 0, first_ = 0;
	std::int32_t x_ = 0, y_ = 0, width_ = 0, step_ = 0;
	bool open_ = false;
};

// The rings stock draws with the menu (DisplayCover.cpp, CalculateTraitRange): the spotter's
// range and twice that around the merc, and the tiles around the one aimed at.
enum class Ring : std::uint8_t { None, First, Second };
constexpr Ring RingAt(std::int32_t fromMerc, std::int32_t fromTarget, std::int32_t range) noexcept
{
	return range && fromMerc == range ? Ring::First : range && fromMerc == range * 2 ? Ring::Second :
		fromTarget == 1 ? Ring::First : Ring::None;
}

// What stock's tactical keys do here (Turn Based Input.cpp). The letter tells whether Shift
// is down, and like stock a key looks only at the modifiers it has a meaning for.
enum class KeyAct : std::uint8_t
{
	None, Menu, PlanBox, PlanBuild, PlanTearDown, CoverBox, EnemyView, MercView, EnemyTraps, TrapNetwork, Ahead
};
constexpr KeyAct KeyMeans(std::uint32_t key, bool ctrl, bool alt) noexcept
{
	switch (key)
	{
		case L'$': return ctrl ? KeyAct::None : KeyAct::Menu;
		// Alt+A alone is first aid for all.
		case L'a': return ctrl ? alt ? KeyAct::PlanBox : KeyAct::PlanBuild : alt ? KeyAct::None : KeyAct::Menu;
		case L'b': return ctrl && !alt ? KeyAct::PlanTearDown : KeyAct::None;
		case L'c': return ctrl && !alt ? KeyAct::CoverBox : KeyAct::None;
		case L'C': return alt ? KeyAct::EnemyTraps : KeyAct::EnemyView;
		case L'V': return alt ? KeyAct::TrapNetwork : KeyAct::MercView;
		case L'\\': return KeyAct::Ahead;
		default: return KeyAct::None;
	}
}

// Stock's order of the displays that one key goes through (ToggleTrapNetworkView).
constexpr CoopSession::CoopDisplay NextTrapDisplay(CoopSession::CoopDisplay shown) noexcept
{
	using CoopSession::CoopDisplay;
	switch (shown)
	{
		case CoopDisplay::Detector: return CoopDisplay::Network;
		case CoopDisplay::Network: return CoopDisplay::Colouring;
		case CoopDisplay::Colouring: return CoopDisplay::NetA;
		case CoopDisplay::NetA: return CoopDisplay::NetB;
		case CoopDisplay::NetB: return CoopDisplay::NetC;
		case CoopDisplay::NetC: return CoopDisplay::NetD;
		case CoopDisplay::NetD: return CoopDisplay::Off;
		default: return CoopDisplay::Detector;
	}
}

// The sixteen buttons of stock's cover menu, from 0 (TacticalCoverMessageBoxCallBack).
inline constexpr std::size_t CoverButtons = 16;
inline constexpr int CoverButtonRoles = 4;
constexpr CoopSession::CoopDisplay CoverButtonDisplay(int button) noexcept
{
	using CoopSession::CoopDisplay;
	constexpr CoopDisplay Displays[CoverButtons] = {CoopDisplay::Off, CoopDisplay::EnemyView, CoopDisplay::MercView, CoopDisplay::Count,
		CoopDisplay::Count, CoopDisplay::Plan, CoopDisplay::Tracker, CoopDisplay::Shots, CoopDisplay::Network, CoopDisplay::Colouring,
		CoopDisplay::Detector, CoopDisplay::Count, CoopDisplay::NetA, CoopDisplay::NetB, CoopDisplay::NetC, CoopDisplay::NetD};
	return button >= 0 && button < static_cast<int>(CoverButtons) ? Displays[button] : CoopDisplay::Count;
}
// What a click on it shows: the plan, the tracker and the chance to hit go off with their
// own button again.
constexpr CoopSession::CoopDisplay CoverButtonPressed(int button, CoopSession::CoopDisplay shown) noexcept
{
	using CoopSession::CoopDisplay;
	const CoopDisplay display = CoverButtonDisplay(button);
	return (display == CoopDisplay::Plan || display == CoopDisplay::Tracker || display == CoopDisplay::Shots) && shown == display
		? CoopDisplay::Off : display;
}

// What stock's chance display also colours while a throw or a bomb's place is chosen
// (CalculateWeapondata): where the blast reaches, and beyond it where its splinters do.
enum class BlastReach : std::uint8_t { None, Explosion, Splinters };
constexpr BlastReach BlastReaches(std::int32_t away, std::uint32_t explosion, std::uint32_t splinters) noexcept
{
	if (away < 0) return BlastReach::None;
	const std::uint32_t distance = static_cast<std::uint32_t>(away);
	return explosion > 0 && distance <= explosion ? BlastReach::Explosion :
		splinters > 0 && distance <= splinters ? BlastReach::Splinters : BlastReach::None;
}
}

#endif
