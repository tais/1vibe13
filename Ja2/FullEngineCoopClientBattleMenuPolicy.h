#ifndef JA2_FULL_ENGINE_COOP_CLIENT_BATTLE_MENU_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_BATTLE_MENU_POLICY_H

#include <Multiplayer/CoopBattleMenus.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's menus over the battle (Tactical/Interface.cpp PopupMovementMenu and
// PopupDoorOpenMenu, Tactical/Handle UI.cpp UIHandleMAdjustStanceMode) as numbers only:
// where the panel and its nine buttons stand, which picture a button shows, when it is
// grey, when the right button is held long enough, and what the up and down arrows mean.
// Pure, so it is unit-tested without the renderer.
namespace CoopBattleMenu
{
struct Place
{
	std::int32_t x = 0, y = 0;
};

// Stock's panel (BUTTON_PANEL_WIDTH and _HEIGHT) with three by three buttons.
inline constexpr std::int32_t PanelWidth = 78, PanelHeight = 76;
inline constexpr std::int32_t ButtonsLeft = 9, ButtonsTop = 8, ButtonStep = 20;
inline constexpr std::size_t Buttons = 9;

// Stock's order of checks: not left of or above the screen, then not past its right
// edge or into the panel at the bottom.
inline Place KeepPanelInView(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t bottom) noexcept
{
	Place place{x < 0 ? 0 : x, y < 0 ? 0 : y};
	if (place.x + PanelWidth > width) place.x = width - PanelWidth;
	if (place.y + PanelHeight > bottom) place.y = bottom - PanelHeight;
	return place;
}
// The action menu opens with its first button under the mouse.
inline Place ActionMenuPlace(std::int32_t mouseX, std::int32_t mouseY, std::int32_t width, std::int32_t bottom) noexcept
{
	return KeepPanelInView(mouseX - 18, mouseY - 18, width, bottom);
}
// The door menu stands over the merc, centred on their picture.
inline Place DoorMenuPlace(std::int32_t left, std::int32_t top, std::int32_t actorWidth, std::int32_t actorHeight,
	std::int32_t width, std::int32_t bottom) noexcept
{
	return KeepPanelInView(left - (PanelWidth - actorWidth) / 2, top - (PanelHeight - actorHeight) / 2, width, bottom);
}
inline Place ButtonPlace(Place panel, std::size_t button) noexcept
{
	return {panel.x + ButtonsLeft + static_cast<std::int32_t>(button % 3) * ButtonStep,
		panel.y + ButtonsTop + static_cast<std::int32_t>(button / 3) * ButtonStep};
}
// The button under a point, or -1.
inline std::int32_t ButtonAt(Place panel, std::int32_t x, std::int32_t y) noexcept
{
	const std::int32_t column = x - panel.x - ButtonsLeft, row = y - panel.y - ButtonsTop;
	if (column < 0 || row < 0 || column >= 3 * ButtonStep || row >= 3 * ButtonStep) return -1;
	return row / ButtonStep * 3 + column / ButtonStep;
}
inline bool OnPanel(Place panel, std::int32_t x, std::int32_t y) noexcept
{
	return x >= panel.x && x < panel.x + PanelWidth && y >= panel.y && y < panel.y + PanelHeight;
}

using Entry = CoopSession::CoopBattleMenuEntry;
// The middle button closes the menu.
inline constexpr Entry CancelEntry = Entry::Count;
// Row by row, as stock places them.
inline constexpr std::array<Entry, Buttons> ActionButtons{{
	Entry::Look, Entry::Run, Entry::Walk,
	Entry::Action, CancelEntry, Entry::Sneak,
	Entry::Talk, Entry::Hand, Entry::Crawl}};

// What the action button does with the thing in the merc's hand.
enum class HandUse : std::uint8_t { None, Punch, Gun, Blade, Explosive, Medkit, Toolkit, Wirecutters };

// The first of a button's three pictures in newicons3.sti: idle, under the mouse, pressed.
inline std::int32_t ActionPicture(Entry entry, HandUse hand) noexcept
{
	switch (entry)
	{
		case Entry::Run: return 0;
		case Entry::Walk: return 3;
		case Entry::Sneak: return 6;
		case Entry::Crawl: return 9;
		case Entry::Look: return 12;
		case Entry::Hand: return 18;
		case Entry::Talk: return 21;
		case Entry::Action:
			switch (hand)
			{
				case HandUse::Gun: return 24;
				case HandUse::Blade: return 27;
				case HandUse::Medkit: return 30;
				case HandUse::Punch: return 33;
				case HandUse::Explosive: return 36;
				case HandUse::Toolkit: return 39;
				case HandUse::Wirecutters: return 42;
				case HandUse::None: break;
			}
			break;
		case Entry::Count: break;
	}
	return 15;
}

// Whether stock greys the button. Until the server's row for the merc is here (null),
// only what the hand holds decides; the server checks every order again.
inline bool ActionGreyed(Entry entry, HandUse hand, const CoopSession::CoopBattleMenuMerc* merc) noexcept
{
	if (entry == CancelEntry) return false;
	return (entry == Entry::Action && hand == HandUse::None) || (merc != nullptr && merc->isGreyed(entry));
}

// What an event does to the open action menu (BtnMovementCallback,
// MovementMenuBackregionCallback, HandleMenuKeys).
enum class MenuEvent : std::uint8_t { LeftDown, LeftUp, RightDown, RightUp, Escape, Other };
struct MenuAnswer
{
	bool closes = false;
	// Beside the buttons, and Esc: back to moving, whatever cursor was up
	// (CancelMovementMenu). The Cancel button leaves the cursor as it was.
	bool moves = false;
	Entry entry = CancelEntry;
};
// `button` is the one under the mouse, or -1; `pressed` the one the left button went down on.
// Stock's menu takes the right button too and does nothing with it.
inline MenuAnswer AnswerActionMenu(MenuEvent event, std::int32_t button, std::int32_t& pressed, HandUse hand,
	const CoopSession::CoopBattleMenuMerc* merc) noexcept
{
	if (event == MenuEvent::Escape) return {true, true, CancelEntry};
	if (event == MenuEvent::LeftDown) pressed = button;
	if (event != MenuEvent::LeftUp) return {};
	const std::int32_t down = pressed;
	pressed = -1;
	if (button < 0) return {true, true, CancelEntry};
	if (button != down || button >= static_cast<std::int32_t>(Buttons)) return {};
	const Entry entry = ActionButtons[static_cast<std::size_t>(button)];
	if (ActionGreyed(entry, hand, merc)) return {};
	return {true, false, entry};
}

// Stock's right button in the battle (Real Time Input.cpp, Turn Based Input.cpp): a click
// acts when it is let go, unless the button was held so long that it opened a menu.
class RightButton
{
public:
	static constexpr std::uint64_t HoldMilliseconds = 250;

	void press(std::uint64_t now) noexcept
	{
		down_ = true;
		held_ = false;
		since_ = now;
	}
	// True once, when the button has been down for stock's delay.
	bool held(std::uint64_t now) noexcept
	{
		if (!down_ || held_ || now - since_ < HoldMilliseconds) return false;
		held_ = true;
		return true;
	}
	// The hold came to nothing: letting go is a click again.
	void refuse() noexcept { held_ = false; since_ = ~std::uint64_t{0}; down_ = false; }
	// True when this was a click.
	bool release() noexcept
	{
		const bool click = !held_;
		down_ = held_ = false;
		return click;
	}
	void reset() noexcept { *this = {}; }

private:
	bool down_ = false, held_ = false;
	std::uint64_t since_ = 0;
};

// Stock's arrows beside a merc (guiShowUPDownArrows).
enum ArrowBits : std::uint8_t
{
	UpBeside = 1, DownBeside = 2, UpOne = 4, UpTwo = 8, UpClimb = 16, DownOne = 32, DownTwo = 64, DownClimb = 128
};
enum class ArrowPicture : std::uint8_t { Up, Down, ClimbUp, ClimbDown };
struct Arrow
{
	ArrowPicture picture = ArrowPicture::Up;
	// From the merc's feet.
	std::int32_t dx = 0, dy = 0;
};
struct Arrows
{
	std::array<Arrow, 3> at{};
	std::size_t count = 0;
};
// Interface.cpp, RenderArrows: where each picture stands.
inline Arrows ArrowsFor(std::uint8_t shown) noexcept
{
	Arrows arrows;
	const auto put = [&](ArrowPicture picture, std::int32_t dx, std::int32_t dy) {
		if (arrows.count < arrows.at.size()) arrows.at[arrows.count++] = {picture, dx, dy};
	};
	if (shown & UpBeside) put(ArrowPicture::Up, 10, -30);
	if (shown & UpOne) put(ArrowPicture::Up, -10, -50);
	if (shown & UpTwo)
	{
		put(ArrowPicture::Up, -10, -70);
		put(ArrowPicture::Up, -10, -50);
	}
	if (shown & UpClimb) put(ArrowPicture::ClimbUp, -10, -70);
	if (shown & DownBeside) put(ArrowPicture::Down, 10, -10);
	if (shown & DownOne) put(ArrowPicture::Down, -10, 10);
	if (shown & DownTwo)
	{
		put(ArrowPicture::Down, -10, 10);
		put(ArrowPicture::Down, -10, 30);
	}
	if (shown & DownClimb) put(ArrowPicture::ClimbDown, -10, 10);
	return arrows;
}

// The left button pressed on the selected merc and drawn up or down
// (UIHandleMAdjustStanceMode, UIHandlePADJAdjustStance): 40 points are one stance, 80 two,
// and past the last one a merc under a roof climbs up, one at its edge down.
class StanceDrag
{
public:
	// Stock's heights, the lowest first.
	enum Height : std::int8_t { Prone = 0, Crouched = 1, Standing = 2 };
	struct Order
	{
		// 0: none of them.
		std::int8_t climb = 0;
		bool stance = false;
		Height height = Standing;
	};

	bool active() const noexcept { return active_; }
	std::uint8_t arrows() const noexcept { return shown_; }

	void begin(std::int32_t y, Height height, bool roofAbove, bool groundBelow) noexcept
	{
		*this = {};
		active_ = true;
		from_ = y;
		height_ = height;
		roofAbove_ = roofAbove;
		groundBelow_ = groundBelow && !roofAbove;
		up_ = static_cast<std::int8_t>(Standing - height + (roofAbove_ ? 1 : 0));
		down_ = static_cast<std::int8_t>(height - Prone + (groundBelow_ ? 1 : 0));
	}
	void move(std::int32_t y) noexcept
	{
		if (!active_ || y == from_) return;
		const bool upward = y < from_;
		const std::int32_t distance = upward ? from_ - y : y - from_;
		// Stock leaves the arrows as they were where the merc can't go any further.
		std::int8_t steps = 0;
		if (upward) steps = distance < 40 ? 0 : distance == 40 ? -1 : distance < 80 ? 1 : distance < 100 ? 2 : 3;
		else steps = distance < 40 ? 0 : distance < 80 ? 1 : distance == 80 ? -1 : distance < 100 ? 2 : distance == 100 ? -1 : 3;
		const std::int8_t most = upward ? up_ : down_;
		if (steps < 0 || most < (steps == 0 ? 1 : steps)) return;
		const bool climbs = steps > 0 && steps == most && (upward ? roofAbove_ : groundBelow_);
		if (steps == 3 && !climbs) return;
		climb_ = !climbs ? std::int8_t{0} : upward ? std::int8_t{1} : std::int8_t{-1};
		steps_ = upward ? steps : static_cast<std::int8_t>(-steps);
		if (steps == 0) shown_ = UpBeside | DownBeside;
		else if (climbs) shown_ = upward ? UpClimb : DownClimb;
		else shown_ = upward ? (steps == 1 ? UpOne : UpTwo) : (steps == 1 ? DownOne : DownTwo);
	}
	Order release() noexcept
	{
		Order order;
		if (active_ && steps_ != 0)
		{
			order.climb = climb_;
			if (climb_ == 0)
			{
				const int height = height_ + steps_;
				order.height = height <= Prone ? Prone : height >= Standing ? Standing : Crouched;
				order.stance = order.height != height_;
			}
		}
		*this = {};
		return order;
	}
	void cancel() noexcept { *this = {}; }

private:
	bool active_ = false, roofAbove_ = false, groundBelow_ = false;
	std::int32_t from_ = 0;
	Height height_ = Standing;
	std::int8_t up_ = 0, down_ = 0, steps_ = 0, climb_ = 0;
	std::uint8_t shown_ = UpBeside | DownBeside;
};

// Stock's assignment menu in a sector stands beside the merc (Assignments.cpp,
// SetTacticalPopUpAssignmentBoxXY).
inline Place SectorAssignPlace(std::int32_t left, std::int32_t top, std::int32_t width, std::int32_t height) noexcept
{
	Place place{(left < 0 ? 0 : left) + 30, top < 0 ? 0 : top};
	if (place.x + 100 > width) place.x = width - 100;
	if (place.y + 130 > height - 160) place.y = height - 290;
	return place;
}
// Its boxes are drawn: pulls them all back onto the map, as stock does when a second box
// opens (CheckAndUpdateTacticalAssignmentPopUpPositions). `right` and `bottom` are theirs.
inline Place KeepAssignBoxesInView(Place place, std::int32_t right, std::int32_t bottom, std::int32_t width,
	std::int32_t height) noexcept
{
	if (right >= width) place.x -= right - (width - 1);
	if (bottom >= height - 120) place.y -= bottom - (height - 121);
	if (place.x < 0) place.x = 0;
	if (place.y < 0) place.y = 0;
	return place;
}
}

#endif
