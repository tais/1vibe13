#ifndef MULTIPLAYER_COOP_CAMPAIGN_START_H
#define MULTIPLAYER_COOP_CAMPAIGN_START_H

#include "CoopBook.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The start of a campaign, as in stock: the players sit at the laptop, hire their
// first mercs with the campaign's money, and nothing happens in Arulco until the
// helicopter takes off. Stock lands the moment its player lets time run. Two players
// must both want that, so each says when they are ready, and the helicopter leaves
// once everyone who is there has said so. One player alone just goes.
//
// Page 0 of the shared book's chapter CampaignStart tells a player how far that is.
// There is no page before and after: the first team is chosen once in a campaign.
// Page 1 has the campaign's settings as stock's V key prints them, in the server's words.
namespace CoopSession
{
// Ready to land, or not after all: one flag.
inline constexpr std::uint16_t CoopCampaignStartReadyOrder = CoopBookOrderKind(CoopBookChapter::CampaignStart, 0);

// The answer to a ready order that was refused because nobody has been hired yet:
// the client shows stock's box about that.
inline constexpr std::uint32_t CoopCampaignStartNobodyHired = 1;

inline constexpr std::size_t CoopCampaignStartPageWireSize = 5;

inline constexpr std::uint8_t CoopCampaignSettingsPage = 1;
inline constexpr std::size_t MaximumCoopCampaignSettingsLines = 32;
// As long as a line of the message list may be (CoopMessageLogLineUnits).
inline constexpr std::size_t MaximumCoopCampaignSettingsLine = 240;

struct CoopCampaignStartPage
{
	// Mercs the players have hired so far, everybody's together.
	std::uint16_t hired = 0;
	// This player has said they are ready to land.
	bool ready = false;
	// The other players who are here, and how many of them are ready.
	std::uint8_t others = 0;
	std::uint8_t othersReady = 0;

	bool operator==(const CoopCampaignStartPage& other) const noexcept
	{
		return hired == other.hired && ready == other.ready && others == other.others && othersReady == other.othersReady;
	}
	bool operator!=(const CoopCampaignStartPage& other) const noexcept { return !(*this == other); }
};

// Nobody is ready while nobody is hired: there is no landing to be ready for.
inline bool ValidCoopCampaignStartPage(const CoopCampaignStartPage& page) noexcept
{
	return page.others < MaximumAuthorityPeers && page.othersReady <= page.others &&
		(page.hired != 0 || (!page.ready && page.othersReady == 0));
}

inline bool WriteCoopCampaignStartPage(const CoopCampaignStartPage& page, CoopBookWriter& output)
{
	if (!ValidCoopCampaignStartPage(page)) return false;
	output.u16(page.hired);
	output.flag(page.ready);
	output.u8(page.others);
	output.u8(page.othersReady);
	return true;
}

inline bool ReadCoopCampaignStartPage(const std::vector<std::uint8_t>& bytes, CoopCampaignStartPage& output)
{
	CoopBookReader input(bytes);
	CoopCampaignStartPage page;
	page.hired = input.u16();
	page.ready = input.flag();
	page.others = input.u8();
	page.othersReady = input.u8();
	if (!input.done() || !ValidCoopCampaignStartPage(page)) return false;
	output = page;
	return true;
}

inline bool ReadCoopCampaignStartReady(const std::vector<std::uint8_t>& bytes, bool& ready)
{
	CoopBookReader input(bytes);
	const bool value = input.flag();
	if (!input.done()) return false;
	ready = value;
	return true;
}

// The settings' lines; what does not fit is left out, never cut in the middle of the page.
inline bool WriteCoopCampaignSettings(const std::vector<std::wstring>& lines, CoopBookWriter& output)
{
	std::uint16_t count = 0;
	for (const auto& line : lines)
		if (!line.empty() && count < MaximumCoopCampaignSettingsLines) ++count;
	if (!count) return false;
	output.u16(count);
	for (const auto& line : lines)
	{
		if (line.empty()) continue;
		if (!count--) break;
		output.text(line.c_str(), MaximumCoopCampaignSettingsLine);
	}
	return true;
}

inline bool ReadCoopCampaignSettings(const std::vector<std::uint8_t>& bytes, std::vector<std::wstring>& output)
{
	CoopBookReader input(bytes);
	const std::size_t count = input.count(2);
	if (!count || count > MaximumCoopCampaignSettingsLines) return false;
	std::vector<std::wstring> lines;
	for (std::size_t i = 0; i < count; ++i)
	{
		lines.push_back(input.text(MaximumCoopCampaignSettingsLine));
		if (lines.back().empty()) return false;
	}
	if (!input.done()) return false;
	output = std::move(lines);
	return true;
}

// Server: who is ready to land, and when the helicopter leaves.
class CoopCampaignStartReadiness
{
public:
	// A player whose line broke this short a time ago is still at the table: the game
	// does not leave without them, and the other one does not land alone by accident.
	static constexpr std::uint64_t GoneAfterMilliseconds = 30000;

	// Once a frame while the first team is chosen: who is here and how many are hired.
	void observe(const std::vector<PeerIdentity>& present, std::size_t hired, std::uint64_t nowMilliseconds)
	{
		hired_ = hired;
		for (auto& seat : seats_) seat.here = false;
		for (const auto& player : present)
		{
			if (IsZero(player)) continue;
			Seat* seat = find(player);
			if (!seat)
			{
				seats_.push_back({player, 0, false, false});
				seat = &seats_.back();
			}
			seat->here = true;
			seat->seen = nowMilliseconds;
		}
		seats_.erase(std::remove_if(seats_.begin(), seats_.end(), [&](const Seat& seat) {
			return !seat.here && nowMilliseconds - seat.seen >= GoneAfterMilliseconds;
		}), seats_.end());
		if (!hired_) for (auto& seat : seats_) seat.ready = false;
	}
	// False when there is nobody to land with, or the player is not known.
	bool say(const PeerIdentity& player, bool ready) noexcept
	{
		Seat* const seat = find(player);
		if (!seat || (ready && !hired_)) return false;
		seat->ready = ready;
		return true;
	}
	bool anybodyHired() const noexcept { return hired_ != 0; }
	bool ready(const PeerIdentity& player) const noexcept
	{
		const Seat* const seat = find(player);
		return seat && seat->ready;
	}
	bool landing() const noexcept
	{
		return hired_ != 0 && std::any_of(seats_.begin(), seats_.end(), [](const Seat& seat) { return seat.here; }) &&
			std::all_of(seats_.begin(), seats_.end(), [](const Seat& seat) { return seat.ready; });
	}
	CoopCampaignStartPage page(const PeerIdentity& player) const noexcept
	{
		CoopCampaignStartPage result;
		result.hired = static_cast<std::uint16_t>((std::min)(hired_, std::size_t{0xFFFF}));
		for (const auto& seat : seats_)
		{
			if (seat.player == player) { result.ready = seat.ready; continue; }
			if (result.others + 1u >= MaximumAuthorityPeers) continue;
			++result.others;
			if (seat.ready) ++result.othersReady;
		}
		return result;
	}
	void clear() noexcept
	{
		seats_.clear();
		hired_ = 0;
	}

private:
	struct Seat
	{
		PeerIdentity player{};
		std::uint64_t seen = 0;
		bool here = false;
		bool ready = false;
	};
	Seat* find(const PeerIdentity& player) noexcept
	{
		auto at = std::find_if(seats_.begin(), seats_.end(), [&](const Seat& seat) { return seat.player == player; });
		return at == seats_.end() ? nullptr : &*at;
	}
	const Seat* find(const PeerIdentity& player) const noexcept
	{
		return const_cast<CoopCampaignStartReadiness*>(this)->find(player);
	}
	std::vector<Seat> seats_;
	std::size_t hired_ = 0;
};
}

#endif
