#ifndef JA2_FULL_ENGINE_COOP_CLIENT_ITEM_LISTS_H
#define JA2_FULL_ENGINE_COOP_CLIENT_ITEM_LISTS_H

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// Stock's two item lists in tactical (Interface Items.cpp), without drawing: the
// pickup menu for a pile and the stack popup over the merc's panel. What the merc
// can take or carries stays the server's; these only remember what the player
// looks at and chose.

// One thing in either list, as the server told it.
struct FullEngineCoopClientListedItem
{
	std::uint16_t item = 0;
	std::uint8_t count = 1;
	std::uint32_t money = 0;      // the amount, for money
	// The status bar, 0 to 100; the pickup menu says it in words, but not for
	// ammunition and keys.
	std::uint8_t condition = 0;
	bool hasCondition = false;
	std::uint8_t number = 0;      // its bit in the pile, or its number in the stack
	std::uint64_t thing = 0;      // which thing on the ground it is
};

struct FullEngineCoopClientListPoint { std::int32_t x = 0, y = 0; };

enum class FullEngineCoopClientPickupButton : std::int8_t { None = -1, Ok, Up, All, Down, Cancel };

// Pictures of INTERFACE\itembox.sti: how high the first line, a further line and
// the bottom are, and how wide it is.
struct FullEngineCoopClientPickupFrames
{
	std::int32_t first = 0, further = 0, bottom = 0, width = 0;
	std::array<FullEngineCoopClientListPoint, 5> buttons{};   // their sizes, in the button's order
};

struct FullEngineCoopClientPickupLayout
{
	static constexpr std::int32_t Lines = 6, LineHeight = 26, PictureX = 10, PictureY = 12;
	static constexpr std::int32_t TextX = 56, TextY = 22, TextWidth = 109;
	std::int32_t left = 0, top = 0, width = 0, height = 0, bottom = 0, lines = 0;
	bool scrolls = false;
	FullEngineCoopClientPickupFrames frames{};

	// Beside the mouse, its middle at the mouse, whole above the merc's panel.
	static FullEngineCoopClientPickupLayout At(std::int32_t mouseX, std::int32_t mouseY, std::size_t items,
		const FullEngineCoopClientPickupFrames& frames, std::int32_t screenWidth, std::int32_t viewTop,
		std::int32_t panelTop) noexcept
	{
		FullEngineCoopClientPickupLayout layout;
		layout.frames = frames;
		layout.scrolls = items > static_cast<std::size_t>(Lines);
		layout.lines = layout.scrolls ? Lines : static_cast<std::int32_t>(items);
		layout.bottom = frames.first + (layout.lines - 1) * frames.further;
		layout.height = layout.bottom + frames.bottom;
		layout.width = frames.width;
		layout.left = mouseX + frames.width > screenWidth ? screenWidth - frames.width - 10 : mouseX + 10;
		layout.top = (std::max)(mouseY - layout.height / 2, viewTop);
		if (layout.top + layout.height > panelTop) layout.top = panelTop - layout.height;
		return layout;
	}
	FullEngineCoopClientListPoint button(FullEngineCoopClientPickupButton which) const noexcept
	{
		constexpr std::array<FullEngineCoopClientListPoint, 5> places{{{16, 6}, {55, 5}, {79, 6}, {111, 5}, {141, 6}}};
		const auto at = places[static_cast<std::size_t>(which)];
		return {left + at.x, top + bottom + at.y};
	}
	FullEngineCoopClientPickupButton buttonAt(std::int32_t x, std::int32_t y) const noexcept
	{
		for (std::size_t index = 0; index < frames.buttons.size(); ++index)
		{
			const auto which = static_cast<FullEngineCoopClientPickupButton>(index);
			if (!scrolls && (which == FullEngineCoopClientPickupButton::Up || which == FullEngineCoopClientPickupButton::Down))
				continue;
			const auto at = button(which);
			if (x >= at.x && x < at.x + frames.buttons[index].x && y >= at.y && y < at.y + frames.buttons[index].y) return which;
		}
		return FullEngineCoopClientPickupButton::None;
	}
	// The line under the mouse, -1 beside them.
	std::int32_t lineAt(std::int32_t x, std::int32_t y) const noexcept
	{
		const std::int32_t from = top + PictureY + 1;
		if (x < left || x >= left + width || y < from || y >= top + PictureY + lines * LineHeight) return -1;
		return (std::min)((y - from) / LineHeight, lines - 1);
	}
};

class FullEngineCoopClientPickupMenu
{
public:
	static constexpr std::size_t Most = 64;
	using Items = std::array<FullEngineCoopClientListedItem, Most>;

	void open(TacticalEntityId merc, std::uint64_t world, std::uint64_t revision, std::int32_t grid,
		const Items& items, std::size_t count, std::int32_t mouseX, std::int32_t mouseY) noexcept
	{
		*this = {};
		if (!merc.valid() || revision == 0 || count == 0 || count > Most) return;
		open_ = true;
		merc_ = merc; world_ = world; revision_ = revision; grid_ = grid;
		items_ = items; count_ = count; mouseX_ = mouseX; mouseY_ = mouseY;
	}
	// The server told the pile again: the choice stays while the same things lie
	// there, else the player chooses from what is left.
	void refresh(std::uint64_t revision, const Items& items, std::size_t count) noexcept
	{
		if (!open_) return;
		bool same = count == count_;
		for (std::size_t index = 0; same && index < count; ++index)
			same = items[index].thing == items_[index].thing && items[index].item == items_[index].item &&
				items[index].count == items_[index].count;
		if (!same)
		{
			open(merc_, world_, revision, grid_, items, count, mouseX_, mouseY_);
			return;
		}
		revision_ = revision;
		items_ = items;
	}
	void close() noexcept { *this = {}; }
	bool isOpen() const noexcept { return open_; }
	TacticalEntityId merc() const noexcept { return merc_; }
	std::uint64_t world() const noexcept { return world_; }
	std::uint64_t revision() const noexcept { return revision_; }
	std::int32_t grid() const noexcept { return grid_; }
	std::int32_t mouseX() const noexcept { return mouseX_; }
	std::int32_t mouseY() const noexcept { return mouseY_; }
	std::size_t size() const noexcept { return count_; }
	std::size_t firstLine() const noexcept { return first_; }
	const FullEngineCoopClientListedItem* line(std::size_t line) const noexcept
	{
		const std::size_t index = first_ + line;
		return line < static_cast<std::size_t>(FullEngineCoopClientPickupLayout::Lines) && index < count_ ? &items_[index] : nullptr;
	}
	bool chosen(std::size_t line) const noexcept
	{ return this->line(line) != nullptr && ((chosen_ >> (first_ + line)) & 1u) != 0; }
	bool canPageUp() const noexcept { return first_ != 0; }
	bool canPageDown() const noexcept
	{ return first_ + static_cast<std::size_t>(FullEngineCoopClientPickupLayout::Lines) < count_; }
	bool canTake() const noexcept { return chosen_ != 0; }
	// The bits of the pile the player saw; 0 with nothing chosen.
	std::uint64_t choice() const noexcept
	{
		std::uint64_t bits = 0;
		for (std::size_t index = 0; index < count_; ++index)
			if ((chosen_ >> index) & 1u) bits |= std::uint64_t{1} << items_[index].number;
		return bits;
	}

	void toggle(std::size_t line) noexcept
	{ if (this->line(line) != nullptr) chosen_ ^= std::uint64_t{1} << (first_ + line); }
	// Stock's All button: everything, and again nothing.
	void toggleAll() noexcept
	{
		const std::uint64_t all = count_ >= 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << count_) - 1;
		all_ = !all_;
		chosen_ = all_ ? all : 0;
	}
	// Stock scrolls by whole pages.
	void page(bool down) noexcept
	{
		constexpr std::size_t lines = static_cast<std::size_t>(FullEngineCoopClientPickupLayout::Lines);
		if (down && canPageDown()) first_ += lines;
		else if (!down && canPageUp()) first_ -= lines;
	}

private:
	bool open_ = false, all_ = false;
	TacticalEntityId merc_{};
	std::uint64_t world_ = 0, revision_ = 0, chosen_ = 0;
	std::int32_t grid_ = -1, mouseX_ = 0, mouseY_ = 0;
	std::size_t count_ = 0, first_ = 0;
	Items items_{};
};

// Stock's stack popup: a cell for every object. For a single item it shows what is
// attached to it instead, until stock's item box is here: a click takes one off.
struct FullEngineCoopClientStackPopupLayout
{
	// The pocket's size picks the picture in INTERFACE\extra_inventory.STI.
	enum class Cell : std::uint8_t { Small, Medium, Big };
	std::int32_t left = 0, top = 0, height = 0, cellWidth = 29, perRow = 7;
	Cell cell = Cell::Small;

	// The merc's panel's top left corner on the screen; heights and the small
	// cell's width are the picture's.
	static FullEngineCoopClientStackPopupLayout At(std::int32_t panelLeft, std::int32_t panelTop, bool newInventory,
		std::uint16_t slot, std::int32_t smallWidth, std::int32_t height) noexcept
	{
		FullEngineCoopClientStackPopupLayout layout;
		layout.left = panelLeft + (newInventory ? 248 : 213);
		layout.top = panelTop;
		layout.height = height;
		layout.cellWidth = smallWidth;
		// Stock's BIGPOCKSTART to BIGPOCKFINAL and MEDPOCKSTART to MEDPOCKFINAL.
		if (newInventory && slot >= 14 && slot < 21) { layout.cell = Cell::Big; layout.cellWidth = 75; layout.perRow = 5; }
		else if (newInventory && slot >= 21 && slot < 25) { layout.cell = Cell::Medium; layout.cellWidth = 58; layout.perRow = 6; }
		return layout;
	}
	std::int32_t itemWidth() const noexcept { return cell == Cell::Big ? 60 : cell == Cell::Medium ? 43 : 29; }
	FullEngineCoopClientListPoint at(std::size_t index) const noexcept
	{
		const auto cellIndex = static_cast<std::int32_t>(index);
		return {left + cellIndex % perRow * cellWidth, top + cellIndex / perRow * height};
	}
	std::int32_t cellAt(std::int32_t x, std::int32_t y, std::size_t cells) const noexcept
	{
		for (std::size_t index = 0; index < cells; ++index)
		{
			const auto corner = at(index);
			if (x >= corner.x && x < corner.x + cellWidth && y >= corner.y && y < corner.y + height)
				return static_cast<std::int32_t>(index);
		}
		return -1;
	}
};

class FullEngineCoopClientStackPopup
{
public:
	void open(TacticalEntityId merc, std::uint16_t slot, std::uint16_t item, bool attachments) noexcept
	{
		open_ = merc.valid() && item != 0;
		merc_ = merc; slot_ = slot; item_ = item; attachments_ = attachments;
	}
	void close() noexcept { *this = {}; }
	bool isOpen() const noexcept { return open_; }
	TacticalEntityId merc() const noexcept { return merc_; }
	std::uint16_t slot() const noexcept { return slot_; }
	std::uint16_t item() const noexcept { return item_; }
	bool showsAttachments() const noexcept { return attachments_; }

private:
	bool open_ = false, attachments_ = false;
	TacticalEntityId merc_{};
	std::uint16_t slot_ = 0xffff, item_ = 0;
};

#endif
