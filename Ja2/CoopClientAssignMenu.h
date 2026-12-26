#ifndef COOP_CLIENT_ASSIGN_MENU_H
#define COOP_CLIENT_ASSIGN_MENU_H

#include <Multiplayer/CoopAssignments.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// The boxes stock opens beside its assignment menu, on the co-op client: training and its
// stats, repair, snitch, spy, moving items, facilities and their work, prisoners. What is
// in them and what a line does comes from the server (Multiplayer/CoopAssignments.h); this
// is stock's way of opening and closing them (Assignments.cpp: the menus' BtnCallbacks and
// HandleAssignmentExpansionAndHighLight...). The main box itself, squads and militia stay
// with FullEngineCoopClientMapAssign.
class CoopClientAssignMenu
{
public:
	using Box = CoopSession::CoopAssignBox;
	using Act = CoopSession::CoopAssignAct;
	using Line = CoopSession::CoopAssignLine;
	using Page = CoopSession::CoopAssignBoxPage;
	using Menu = CoopSession::CoopAssignMenu;
	static constexpr std::size_t MostOpen = 3;

	std::size_t open() const noexcept { return count_; }
	void close() noexcept { count_ = 0; }
	// Box `column` of the ones that are open; null when there is none.
	const Page* box(const Menu& menu, std::size_t column) const noexcept
	{
		return column < count_ ? find(menu, open_[column]) : nullptr;
	}
	// The server wrote the menu again: a box that is gone from it closes, with those beside it.
	void follow(const Menu& menu) noexcept
	{
		for (std::size_t column = 0; column < count_; ++column)
			if (!find(menu, open_[column])) count_ = column;
	}

	// The main (or EPC) box's line with this number in stock's box, when this menu decides it.
	static const Line* first(const Menu& menu, std::int32_t place) noexcept
	{
		if (menu.boxes.empty()) return nullptr;
		for (const Line& line : menu.boxes.front().lines)
			if (line.place == place) return &line;
		return nullptr;
	}

	// A left click on such a line: the line to order, or null when the click opened a box
	// or did nothing. Stock ignores its main box while another is open beside it.
	const Line* clickFirst(const Menu& menu, std::int32_t place) noexcept
	{
		const Line* const line = first(menu, place);
		if (!line || count_) return nullptr;
		if (line->act == Act::Open) show(menu, line->opens);
		return line->act == Act::Order ? line : nullptr;
	}

	// A click on a line of an open box.
	const Line* click(const Menu& menu, std::size_t column, std::int32_t at, bool right) noexcept
	{
		const Page* const page = box(menu, column);
		if (!page || at < 0 || static_cast<std::size_t>(at) >= page->lines.size()) return nullptr;
		const bool child = column + 1 < count_;
		// The training and the facility box: either button only closes the box beside them.
		if (page->kind == Box::Training || page->kind == Box::Facility)
		{
			if (child || right)
			{
				count_ = column + 1;
				return nullptr;
			}
		}
		// The others know no right button, and the snitch box waits for its own to close.
		if (right || (child && page->kind == Box::Snitch)) return nullptr;
		const Line& line = page->lines[static_cast<std::size_t>(at)];
		if (line.act == Act::Close) count_ = column;
		else if (line.act == Act::Open)
		{
			count_ = column + 1;
			show(menu, line.opens);
		}
		return line.act == Act::Order ? &line : nullptr;
	}

	// The prisoners' box, which opens beside the work once a merc is to question them.
	void showPrisoners(const Menu& menu) noexcept
	{
		for (std::size_t at = 0; at < menu.boxes.size() && count_; ++at)
			if (menu.boxes[at].kind == Box::Prisoners) { show(menu, static_cast<std::uint8_t>(at)); return; }
	}

	// The main box's line the first box hangs from, -1 when nothing is open.
	std::int32_t parentLine(const Menu& menu) const noexcept
	{
		if (!count_ || menu.boxes.empty()) return -1;
		for (const Line& line : menu.boxes.front().lines)
			if (line.act == Act::Open && same(menu.boxes[line.opens], open_[0])) return line.place;
		return -1;
	}
	// The lit line of an open box: the one its open box belongs to, else the one under the
	// mouse unless it is gray.
	std::int32_t highlight(const Menu& menu, std::size_t column, std::size_t mouseColumn, std::int32_t mouseLine) const noexcept
	{
		const Page* const page = box(menu, column);
		if (!page) return -1;
		if (column + 1 < count_)
			for (std::size_t at = 0; at < page->lines.size(); ++at)
				if (page->lines[at].act == Act::Open && same(menu.boxes[page->lines[at].opens], open_[column + 1]))
					return static_cast<std::int32_t>(at);
		if (column != mouseColumn || mouseLine < 0 || static_cast<std::size_t>(mouseLine) >= page->lines.size() ||
			page->lines[static_cast<std::size_t>(mouseLine)].shade == CoopSession::CoopAssignShade::Gray) return -1;
		return mouseLine;
	}

private:
	// A box keeps its kind and key while the server writes the menu again; its number may change.
	struct Spot { Box kind = Box::None; std::uint8_t key = 0; };
	static bool same(const Page& page, const Spot& spot) noexcept { return page.kind == spot.kind && page.key == spot.key; }
	static const Page* find(const Menu& menu, const Spot& spot) noexcept
	{
		for (const Page& page : menu.boxes)
			if (same(page, spot)) return &page;
		return nullptr;
	}
	void show(const Menu& menu, std::uint8_t number) noexcept
	{
		if (number >= menu.boxes.size() || count_ >= MostOpen) return;
		open_[count_++] = {menu.boxes[number].kind, menu.boxes[number].key};
	}

	std::array<Spot, MostOpen> open_{};
	std::size_t count_ = 0;
};

#endif
