#include "DedicatedCoopSections.h"

#include "CoopCampaignSectionData.h"

#include <Multiplayer/CoopCampaignSections.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>

using namespace CoopSession;

namespace
{
// How often a section is read, in milliseconds: on the map, in a sector that is won, and in
// a battle. Zero = not then. In a battle nobody has the laptop open and the mercs change with
// every step; the shop reads the rest. While time runs the mercs change all the time too,
// and they are the largest: an order reads them at once, so they can wait here.
struct Pace { std::uint16_t map, won, battle; };
constexpr std::array<Pace, CoopCampaignSectionCount> Paces{{
	{5000, 5000, 5000}, // Options
	{1000, 2000, 2000}, // World
	{2000, 5000, 5000}, // Availability
	{2000, 5000, 5000}, // Shipments
	{1000, 2000, 2000}, // Laptop
	{2000, 5000, 5000}, // Profiles
	{1000, 2000, 2000}, // Mail
	{1000, 2000, 2000}, // Finances
	{2000, 5000, 5000}, // History
	{2000, 5000, 5000}, // Files
	{5000, 10000, 0},   // Mercs
	{2000, 5000, 5000}, // Company
	{2000, 5000, 5000}, // Intel
	{3000, 5000, 5000}, // Battles
	{3000, 5000, 5000}  // Militia
}};
std::uint16_t PaceNow(const CoopBookView& view, std::size_t section)
{
	const Pace& pace = Paces[section];
	return view.strategic ? pace.map : view.tactical && view.securedSector ? pace.won : pace.battle;
}

struct Stream
{
	CoopCampaignSectionSource source;
	std::array<std::uint64_t, CoopCampaignSectionCount> readAt{};
	std::array<bool, CoopCampaignSectionCount> complained{};
	bool touched = true;
	struct Seat { PeerIdentity player{}; CoopCampaignSectionSeat seat; std::uint64_t usedAt = 0; };
	std::array<Seat, MaximumAuthorityPeers> seats{};
};

// Large, so not on the stack; one campaign runs in this process.
Stream& TheStream()
{
	static const std::unique_ptr<Stream> stream = std::make_unique<Stream>();
	return *stream;
}

std::uint64_t Now()
{
	return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
}

CoopCampaignSectionSeat* SeatFor(Stream& stream, const PeerIdentity& player)
{
	if (player == PeerIdentity{}) return nullptr;
	auto found = std::find_if(stream.seats.begin(), stream.seats.end(),
		[&](const Stream::Seat& seat) { return seat.player == player; });
	if (found == stream.seats.end())
	{
		// The place of who has been away longest: whoever is here writes in every frame.
		found = std::min_element(stream.seats.begin(), stream.seats.end(),
			[](const Stream::Seat& left, const Stream::Seat& right) { return left.usedAt < right.usedAt; });
		*found = {};
		found->player = player;
	}
	found->usedAt = Now();
	return &found->seat;
}

void Read(Stream& stream, std::size_t which, std::uint64_t now)
{
	const auto section = static_cast<CoopCampaignSection>(which);
	stream.readAt[which] = now ? now : 1;
	std::vector<std::uint8_t> bytes;
	if (CaptureCoopCampaignSection(section, bytes) && stream.source.put(section, bytes)) return;
	if (!stream.complained[which])
		std::fprintf(stderr, "[dedicated] campaign section %u could not be read (%u bytes)\n",
			static_cast<unsigned>(which), static_cast<unsigned>(bytes.size()));
	stream.complained[which] = true;
}

void ReadSections(Stream& stream, const CoopBookView& view, std::uint64_t now)
{
	for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
	{
		const std::uint64_t pace = PaceNow(view, i);
		if (!pace) continue;
		if (stream.touched) { Read(stream, i, now); continue; }
		if (stream.readAt[i] && now - stream.readAt[i] < pace) continue;
		// One in a frame: together they would be felt.
		Read(stream, i, now);
		return;
	}
	stream.touched = false;
}
}

void WriteDedicatedCoopSections(const CoopBookView& view, CoopBookPublisher& book)
{
	Stream& stream = TheStream();
	CoopCampaignSectionSeat* const seat = SeatFor(stream, view.player);
	if (!seat) return;
	const std::uint64_t now = Now();
	ReadSections(stream, view, now);
	seat->publish(stream.source, view.connection, now, book);
}

CoopBookAnswer RunDedicatedCoopSectionsHave(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopCampaignSectionSeat* const seat = SeatFor(TheStream(), view.player);
	return MakeCoopBookAnswer(seat && seat->have(order.bytes) ? CoopBookOutcome::Applied : CoopBookOutcome::Invalid);
}

void DedicatedCoopSectionsChanged(const CoopBookView& view, const CoopBookOrder& order)
{
	Stream& stream = TheStream();
	stream.touched = true;
	if (CoopCampaignSectionSeat* const seat = SeatFor(stream, view.player)) seat->applied(order.number);
}
