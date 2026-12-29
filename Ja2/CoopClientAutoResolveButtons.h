#ifndef COOP_CLIENT_AUTO_RESOLVE_BUTTONS_H
#define COOP_CLIENT_AUTO_RESOLVE_BUTTONS_H

#include <Multiplayer/CoopAutoResolve.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Which of stock's autoresolve buttons stand, work and are down, as its own code shows
// and hides them (CreateAutoResolveButtons, SetupDoneInterface, SetupSurrenderInterface,
// DetermineBandageButtonState). Pure: the window draws them, the server decides.
namespace CoopAutoResolveWindow
{
enum class Button : std::uint8_t { Pause, Play, Fast, Finish, Yes, No, Bandage, Retreat, DoneWin, DoneLose };
inline constexpr std::size_t Buttons = 10;

struct ButtonState
{
	bool shown = false, enabled = false, down = false;
};
using ButtonStates = std::array<ButtonState, Buttons>;

inline ButtonStates ButtonsOf(const CoopSession::CoopAutoResolveFight& fight, const CoopSession::CoopAutoResolveState& state) noexcept
{
	using namespace CoopSession;
	ButtonStates out{};
	const auto show = [&out](Button button, bool enabled = true, bool down = false) {
		out[static_cast<std::size_t>(button)] = {true, enabled, down};
	};
	if (state.status == CoopAutoResolveStatus::Fighting)
	{
		if (state.surrenderOffered)
		{
			// The other player's answer is waited for without buttons.
			if (state.surrenderAsked) { show(Button::Yes); show(Button::No); }
			return out;
		}
		show(Button::Pause, true, state.paused);
		show(Button::Play, true, !state.paused && state.speed == CoopAutoResolveSpeed::Play);
		show(Button::Fast, true, !state.paused && state.speed == CoopAutoResolveSpeed::Fast);
		show(Button::Finish, true, !state.paused && state.speed == CoopAutoResolveSpeed::Finish);
		show(Button::Retreat, fight.retreat);
		return out;
	}
	if (state.status == CoopAutoResolveStatus::Victory && state.aliveMercs)
	{
		show(Button::DoneWin);
		show(Button::Bandage, state.bandage == CoopAutoResolveBandage::Allowed);
	}
	else show(Button::DoneLose);
	return out;
}

// What a click on a button asks the server.
inline CoopSession::CoopAutoResolveOrder OrderOf(Button button) noexcept
{
	using Order = CoopSession::CoopAutoResolveOrder;
	switch (button)
	{
		case Button::Pause: return Order::Pause;
		case Button::Play: return Order::Play;
		case Button::Fast: return Order::Fast;
		case Button::Finish: return Order::Finish;
		case Button::Yes: case Button::No: return Order::Surrender;
		case Button::Bandage: return Order::Bandage;
		case Button::Retreat: return Order::RetreatAll;
		case Button::DoneWin: case Button::DoneLose: break;
	}
	return Order::Done;
}

// Stock's window grows out of the pre-battle panel for a second, slowly first
// (DoTransitionFromPreBattleInterfaceToAutoResolve); the percentage it has at that time.
inline constexpr std::uint32_t OpeningMilliseconds = 1000;
inline std::int32_t OpeningPercentage(std::uint64_t milliseconds) noexcept
{
	if (milliseconds >= OpeningMilliseconds) return 100;
	const std::int32_t percentage = static_cast<std::int32_t>(milliseconds * 100 / OpeningMilliseconds);
	const std::int32_t factor = (percentage - 50) * 2;
	return percentage < 50 ? static_cast<std::int32_t>(percentage + percentage * factor * 0.01 + 0.5) :
		static_cast<std::int32_t>(percentage + (100 - percentage) * factor * 0.01 + 0.05);
}
}

#endif
