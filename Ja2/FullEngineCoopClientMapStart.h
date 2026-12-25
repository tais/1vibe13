#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_START_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_START_H

#include "FullEngineCoopClientMapTime.h"

#include <Multiplayer/CoopCampaignStart.h>

#include <cstdint>
#include <optional>

// The map before the first landing, on the client. Stock's player hires a team at
// the laptop, comes back to the map and lets time run: that is the landing. In co-op
// the same controls say "I am ready to land": the arrow for faster, the speed text,
// Space and +. The slower arrow, - or Space again take it back while the teammate is
// not ready yet. The clock's own pause stays what it always is.
//
// With nobody hired stock says in a box what to do first. When the teammate is ready
// and this player is not, a YES/NO box asks. The server decides when to land
// (CoopCampaignStartReadiness); this is only what the player sees and says.
class FullEngineCoopClientMapStart
{
public:
	using Control = FullEngineCoopClientMapTime::Control;
	enum class Box : std::uint8_t { None, NobodyHired, TeammateReady };
	// What the message list says next, once each time.
	enum class Line : std::uint8_t { None, Waiting, TakenBack };

	// Every frame: the server's page, null when no first team is being chosen, and
	// whether the map is up with no other box, menu or order in the way.
	void synchronize(const CoopSession::CoopCampaignStartPage* page, bool usable) noexcept
	{
		if (!page)
		{
			choosing_ = asks_ = false;
			page_ = {};
			box_ = Box::None;
			line_ = Line::None;
			return;
		}
		if (page->ready && page->others > page->othersReady && (!page_.ready || page->othersReady < page_.othersReady))
			line_ = Line::Waiting;
		if (choosing_ && page_.ready && !page->ready) line_ = Line::TakenBack;
		if (page->othersReady > page_.othersReady) asks_ = true;
		choosing_ = true;
		page_ = *page;
		if (page_.ready || !page_.hired || !page_.othersReady) asks_ = false;
		if (!usable || (box_ == Box::NobodyHired && page_.hired) || (box_ == Box::TeammateReady && !asks_)) box_ = Box::None;
		if (usable && asks_ && box_ == Box::None) box_ = Box::TeammateReady;
	}
	bool choosing() const noexcept { return choosing_; }
	const CoopSession::CoopCampaignStartPage& page() const noexcept { return page_; }

	// Whether this time control works here and not on the clock.
	bool takes(Control control) const noexcept { return choosing_ && control != Control::Pause; }
	// As stock draws its two arrows: faster needs somebody to land, slower something to stop.
	bool fasterEnabled() const noexcept { return choosing_ && page_.hired != 0 && !page_.ready; }
	bool slowerEnabled() const noexcept { return choosing_ && page_.ready; }
	// The order a control gives: ready to land, or not after all; none when it only
	// opens a box, says a line or does nothing.
	std::optional<bool> press(Control control, bool usable) noexcept
	{
		if (!takes(control) || !usable) return {};
		if (page_.ready && control != Control::Faster) return false;
		if (control == Control::Slower) return {};
		if (!page_.hired)
		{
			box_ = Box::NobodyHired;
			return {};
		}
		if (!page_.ready) return true;
		if (page_.others > page_.othersReady) line_ = Line::Waiting;
		return {};
	}
	// The server knew better: the last merc hired is gone again.
	void nobodyHired(bool usable) noexcept
	{
		if (choosing_ && usable) box_ = Box::NobodyHired;
	}

	Box box() const noexcept { return box_; }
	// The box's answer; NO is not asked again until the teammate says it anew.
	std::optional<bool> answer(bool yes) noexcept
	{
		const bool question = box_ == Box::TeammateReady;
		box_ = Box::None;
		if (!question) return {};
		asks_ = false;
		return yes ? std::optional<bool>(true) : std::nullopt;
	}
	Line takeLine() noexcept
	{
		const Line line = line_;
		line_ = Line::None;
		return line;
	}

	// Stock begins a campaign at the laptop. True until it has opened once, and only
	// while nobody is hired: whoever comes back later finds the map, as after a load.
	bool wantsLaptop() const noexcept { return choosing_ && !laptop_ && !page_.hired && !page_.ready; }
	void laptopOpened() noexcept { laptop_ = true; }

private:
	CoopSession::CoopCampaignStartPage page_{};
	Box box_ = Box::None;
	Line line_ = Line::None;
	bool choosing_ = false, asks_ = false, laptop_ = false;
};

#endif
