#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_TIME_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_TIME_H

#include <Multiplayer/CoopCampaignStatus.h>
#include <Multiplayer/CoopCampaignTime.h>

#include <cstddef>
#include <cstdint>
#include <optional>

// Stock's strategic-map time controls (Map Screen Interface Bottom.cpp) over
// the replicated clock: which of the two arrow buttons work, and the time
// request each control asks the server for. Pure, so it is unit-tested.
//
// Stock's controls are relative (faster, slower, start/stop) and act on the
// local clock. The co-op request is absolute (pause, 5, 30 or 60 minutes per
// second), so the client works it out from the latest replicated status; if
// that status is old, the server answers Stale and nothing changes.
class FullEngineCoopClientMapTime
{
public:
	// Faster, Slower and Toggle are the arrows, the speed text, +, - and
	// Space; Pause is stock's Pause key and a click on the clock (S5a), and
	// any key or click of the time leader's while the player's pause stands
	// (S5c).
	enum class Control : std::uint8_t { Faster, Slower, Toggle, Pause };

	// Stock's compression levels on the map (Game Clock.h TIME_COMPRESS_*):
	// 5, 30 and 60 minutes per second. X1 is skipped on the map and 6 hours
	// is unreachable there.
	static constexpr std::int8_t FiveMinutes = 2, ThirtyMinutes = 3, SixtyMinutes = 4;

	// Whether the server's clock runs compressed now (stock's IsTimeBeingCompressed).
	static bool running(const CoopSession::CoopCampaignStatus& status) noexcept
	{
		return status.compressionActive && status.compressionMode >= FiveMinutes;
	}

	// Remembers the speed stock would resume at. Stock's stop keeps the level
	// (StopTimeCompression); the co-op pause forgets it (the server sets X0), so
	// the client keeps the last running speed it saw. A tactical visit forgets
	// it as in stock: tactical runs at X1 and the map entry stops it at X0, from
	// which stock's StartTimeCompression resumes at 5 minutes. The Screen calls
	// this every frame, the tactical view's included.
	void observe(const CoopSession::CoopCampaignStatus& status) noexcept
	{
		if (status.sessionEpoch != session_) { session_ = status.sessionEpoch; resume_ = FiveMinutes; }
		if (status.phase == CoopSession::CoopCampaignPhase::Tactical) resume_ = FiveMinutes;
		else if (running(status) && status.compressionMode <= SixtyMinutes) resume_ = status.compressionMode;
	}
	std::int8_t resumeSpeed(const CoopSession::CoopCampaignStatus& status) const noexcept
	{
		// A stop that kept the level (the server's native stops) resumes there, as in stock.
		return status.compressionMode >= FiveMinutes && status.compressionMode <= SixtyMinutes
			? status.compressionMode : resume_;
	}

	// Stock's EnableDisableTimeCompressButtons: "slower" needs the clock
	// running; "faster" is off only at the top speed while running. Both need
	// `allowed` (the local player leads time and nothing holds it).
	static bool fasterEnabled(const CoopSession::CoopCampaignStatus& status, bool allowed) noexcept
	{
		return allowed && !(running(status) && status.compressionMode >= SixtyMinutes);
	}
	static bool slowerEnabled(const CoopSession::CoopCampaignStatus& status, bool allowed) noexcept
	{
		return allowed && running(status);
	}

	// The absolute request for a control, or none when it does nothing.
	std::optional<CoopSession::CoopCampaignTimeAction> request(Control control,
		const CoopSession::CoopCampaignStatus& status, bool allowed) const noexcept
	{
		using Action = CoopSession::CoopCampaignTimeAction;
		if (!allowed) return {};
		// While the player's pause stands, stock takes every key and click to
		// unpause (GetMapKeyboardInput, the pause's screen mask).
		if (status.playerPaused) return Action::PlayerUnpause;
		const bool on = running(status);
		switch (control)
		{
			case Control::Faster:
				// RequestIncreaseInTimeCompression: stopped time starts over at
				// 5 minutes; running time steps up to 60.
				if (!on) return Action::FiveMinutes;
				if (status.compressionMode == FiveMinutes) return Action::ThirtyMinutes;
				if (status.compressionMode == ThirtyMinutes) return Action::SixtyMinutes;
				return {};
			case Control::Slower:
				// RequestDecreaseInTimeCompression: nothing while stopped;
				// running time steps down, and below 5 minutes it stops.
				if (!on) return {};
				if (status.compressionMode >= SixtyMinutes) return Action::ThirtyMinutes;
				if (status.compressionMode == ThirtyMinutes) return Action::FiveMinutes;
				return Action::Pause;
			case Control::Toggle:
				// RequestToggleTimeCompression: stop, or resume at the kept speed.
				if (on) return Action::Pause;
				return Speed(resumeSpeed(status));
			case Control::Pause:
				// HandlePlayerPauseUnPauseOfGame: pauses the game, running or
				// stopped, and shows stock's "Game Paused" box (S5c); the
				// unpause above puts time back as it was.
				return Action::PlayerPause;
		}
		return {};
	}

	// A stop pressed while an earlier order of this player is still under way
	// is kept until that order's answer is here; the clock would run on for all
	// of a slow line's round trip. Only a stop the player sees a reason for:
	// Space on a stopped clock starts it, and a second Space must not undo that.
	void keepStop(Control control, const CoopSession::CoopCampaignStatus& status) noexcept
	{
		stop_ = running(status) && !status.playerPaused && (control == Control::Toggle || control == Control::Pause);
		stopControl_ = control;
	}
	void dropStop() noexcept { stop_ = false; }
	// The kept stop, once: `pending` while the earlier order is unanswered,
	// `allowed` as for request().
	std::optional<CoopSession::CoopCampaignTimeAction> keptStop(
		const CoopSession::CoopCampaignStatus& status, bool allowed, bool pending) noexcept
	{
		if (!stop_ || pending) return {};
		stop_ = false;
		if (!running(status)) return {};
		return request(stopControl_, status, allowed);
	}

	// The row of stock's TimeCompression text table to show: the level while
	// running, "Paused" (row 0) otherwise (DisplayCompressMode).
	static std::size_t speedText(const CoopSession::CoopCampaignStatus& status) noexcept
	{
		return running(status) && status.compressionMode <= SixtyMinutes
			? static_cast<std::size_t>(status.compressionMode) : 0;
	}
	// Stock flashes the stopped speed text, swapping light green and white
	// every 500 ms (PAUSE_GAME_TIMER); running, it stays light green.
	static bool speedTextWhite(const CoopSession::CoopCampaignStatus& status, std::uint64_t milliseconds) noexcept
	{
		return !running(status) && (milliseconds / 500) % 2 == 1;
	}

private:
	static CoopSession::CoopCampaignTimeAction Speed(std::int8_t level) noexcept
	{
		using Action = CoopSession::CoopCampaignTimeAction;
		return level >= SixtyMinutes ? Action::SixtyMinutes : level == ThirtyMinutes ? Action::ThirtyMinutes
			: Action::FiveMinutes;
	}

	std::uint64_t session_ = 0;
	std::int8_t resume_ = FiveMinutes;
	Control stopControl_ = Control::Toggle;
	bool stop_ = false;
};

// Whether the local player may use the map's time controls: the ready time
// leader, in strategic play, with nothing holding the clock that the server
// would refuse (ValidateCoopCampaignTimeRequest, and the native guard: a pause
// lock, such as a merc's quote, refuses every speed as in stock's
// AllowedToTimeCompress) and no request of its own in flight. Stock also
// refuses while a route is being plotted.
inline bool FullEngineCoopClientMapTimeAllowed(const CoopSession::CoopCampaignStatus& status, bool localLeader,
	bool requestPending, bool plotting) noexcept
{
	return localLeader && status.timeLeaderReady && status.phase == CoopSession::CoopCampaignPhase::Strategic &&
		!status.pauseLocked && !status.arrival.decision && !status.meanwhile.id && !status.contractsDue &&
		!status.battleNotice.id && !status.surrenderOffer && !status.campaignComplete && !requestPending && !plotting;
}

#endif
