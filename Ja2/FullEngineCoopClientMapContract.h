#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_CONTRACT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_CONTRACT_H

#include "FullEngineCoopClientMapTeam.h"

#include <Multiplayer/CoopCampaignTeam.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// Stock's contract menu on the co-op client's team list (S2b), as a pure model
// (mapscreen.cpp TeamListContractRegionBtnCallBack, RequestContractMenu,
// CanExtendContractForCharSlot, HandleShadingOfLinesForContractMenu;
// Assignments.cpp CreateContractBox, ContractMenuMvtCallback,
// ContractMenuBtnCallback, AssignmentScreenMaskBtnCallback):
// - a left click in a merc's contract column opens the menu 15 pixels right of
//   the mouse, unless the merc is in transit, a POW or a vehicle carrying
//   passengers;
// - its lines are stock's: the title, a blank line, a day, a week and two weeks
//   with their prices, Dismiss and Cancel. Extending needs an AIM merc well
//   enough to decide and the price in the bank; the shaded lines do nothing;
// - a day, a week or two weeks sends the extension and closes the menu;
//   Dismiss closes it and asks stock's "Are you sure?", whose YES fires the merc;
//   Cancel, a right click on the menu and any click off it close it.
// The server decides: every choice is a campaign action it checks again.
// Unlike stock, opening the menu does not pause the shared clock, so the menu
// closes by itself when its merc leaves the team or can no longer have one.
// A dead merc's menu (stock's Remove Merc) is not here.
// With several mercs selected who can have the menu (HandleSelectedMercsContract,
// CreateContractBoxMultiSelect) the prices are the sums of all of them, one of
// A.I.M. is enough to extend, and Dismiss is shaded: that is for one at a time.
class FullEngineCoopClientMapContract
{
public:
	using Member = CoopSession::CoopCampaignTeamMember;
	using Team = CoopSession::CoopCampaignTeam;
	// Stock's CONTRACT_MENU_* lines.
	enum Line : std::uint8_t { Funds, Space, Day, Week, TwoWeeks, Dismiss, Cancel, LineCount };
	enum class State : std::uint8_t { Closed, Menu, Confirm };
	static constexpr std::int32_t OkLife = 15;  // stock OKLIFE
	// What a click or an answer asks the Screen to send.
	struct Choice
	{
		bool send = false;
		bool dismiss = false;       // else extend
		std::uint8_t length = 0;    // 1 day, 2 one week, 3 two weeks
		TacticalEntityId merc{};
	};

	// CanExtendContractForCharSlot, for a living merc.
	static bool Available(const Member& member) noexcept
	{
		return member.life > 0 && member.assignment != FullEngineCoopClientMapTeam::InTransit &&
			member.assignment != FullEngineCoopClientMapTeam::Pow && !member.vehiclePassengers;
	}

	// HandleShadingOfLinesForContractMenu for one merc. Stock compares the
	// day's price with the balance unsigned and the others signed; an unknown
	// balance shades every extension.
	static bool Shaded(const Member& member, std::uint8_t line, bool balanceKnown, std::int32_t balance) noexcept
	{
		if (line != Day && line != Week && line != TwoWeeks) return false;
		if (!member.aimMerc || member.life < OkLife || !balanceKnown) return true;
		const std::uint32_t price = member.salary[line - Day];
		if (line == Day) return price > static_cast<std::uint32_t>(balance);
		return static_cast<std::int32_t>(price) > balance;
	}

	// The menu's shade for a line: Shaded, and no Dismiss for several.
	bool shaded(const Member& member, std::uint8_t line, bool balanceKnown, std::int32_t balance) const noexcept
	{
		return (several_ && line == Dismiss) || Shaded(member, line, balanceKnown, balance);
	}

	State state() const noexcept { return state_; }
	bool open() const noexcept { return state_ == State::Menu; }
	bool confirming() const noexcept { return state_ == State::Confirm; }
	TacticalEntityId merc() const noexcept { return merc_; }
	std::int32_t x() const noexcept { return x_; }
	std::int32_t y() const noexcept { return y_; }
	// The highlighted line (-1 none).
	std::int32_t highlight() const noexcept { return highlight_; }

	// Opens the menu for a merc at the mouse; false when the merc can't have one.
	bool openFor(const Member& member, std::int32_t mouseX, std::int32_t mouseY) noexcept
	{
		close();
		if (!member.actor.valid() || !Available(member)) return false;
		state_ = State::Menu;
		merc_ = member.actor;
		x_ = mouseX + 15;
		y_ = mouseY;
		return true;
	}
	void close() noexcept { *this = {}; }

	// Follows the replicated team: the menu and its question close once their
	// merc is gone or can no longer have the menu. Returns the merc's record.
	const Member* follow(const Team* team) noexcept
	{
		if (state_ == State::Closed) return nullptr;
		const Member* member = team != nullptr && team->available ? CoopSession::FindCoopCampaignTeamMember(*team, merc_) : nullptr;
		if (member == nullptr || !Available(*member))
		{
			close();
			return nullptr;
		}
		return member;
	}

	// What the menu is about in this frame: the merc it opened for, or all the mercs
	// selected on the list who can have the menu, when there is more than one.
	const Member* together(const Team& team, const FullEngineCoopClientMapTeam& list, const Member& clicked) noexcept
	{
		several_ = false;
		if (state_ != State::Menu || !list.several() || !list.chosen(clicked.actor)) return &clicked;
		sum_ = clicked;
		std::array<std::uint64_t, 3> prices{};
		std::size_t count = 0;
		for (std::size_t row = 0; row < list.count(); ++row)
		{
			const Member* const member = list.member(team, row);
			if (member == nullptr || !list.chosen(member->actor) || !Available(*member)) continue;
			++count;
			sum_.aimMerc = sum_.aimMerc || member->aimMerc;
			for (std::size_t length = 0; length < prices.size(); ++length) prices[length] += member->salary[length];
		}
		if (count < 2) return &clicked;
		several_ = true;
		// More than anybody has shades the line as well as the whole sum would.
		for (std::size_t length = 0; length < prices.size(); ++length)
			sum_.salary[length] = static_cast<std::uint32_t>((std::min)(prices[length], std::uint64_t{INT32_MAX}));
		return &sum_;
	}
	bool several() const noexcept { return several_; }

	// ContractMenuMvtCallback: the line under the mouse highlights, except the
	// title and shaded lines (-1: off the lines).
	void hover(std::int32_t line, const Member& member, bool balanceKnown, std::int32_t balance) noexcept
	{
		highlight_ = -1;
		if (state_ != State::Menu || line <= Funds || line >= LineCount) return;
		if (!shaded(member, static_cast<std::uint8_t>(line), balanceKnown, balance)) highlight_ = line;
	}

	// A mouse release while the menu shows: on a line (-1: off the lines,
	// where stock's screen mask closes the menus).
	Choice release(std::int32_t line, bool right, const Member& member, bool balanceKnown, std::int32_t balance) noexcept
	{
		Choice choice;
		if (state_ != State::Menu) return choice;
		if (right || line < 0 || line >= LineCount)
		{
			close();
			return choice;
		}
		const auto at = static_cast<std::uint8_t>(line);
		if (shaded(member, at, balanceKnown, balance)) return choice;
		if (at == Cancel) close();
		else if (at == Day || at == Week || at == TwoWeeks)
		{
			choice.send = true;
			choice.length = static_cast<std::uint8_t>(at - Day + 1);
			choice.merc = merc_;
			close();
		}
		else if (at == Dismiss)
		{
			const TacticalEntityId merc = merc_;
			close();
			state_ = State::Confirm;
			merc_ = merc;
		}
		return choice;
	}

	// The "Are you sure?" answer (stock's YES or NO button, Enter/y or Esc/n).
	Choice answer(bool yes) noexcept
	{
		Choice choice;
		if (state_ != State::Confirm) return choice;
		if (yes)
		{
			choice.send = true;
			choice.dismiss = true;
			choice.merc = merc_;
		}
		close();
		return choice;
	}

private:
	State state_ = State::Closed;
	TacticalEntityId merc_{};
	std::int32_t x_ = 0, y_ = 0;
	std::int32_t highlight_ = -1;
	bool several_ = false;
	Member sum_{};
};

#endif
