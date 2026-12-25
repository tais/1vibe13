#include "DedicatedCoopSections.h"

#include "CoopCampaignSectionData.h"

#include <Multiplayer/CoopCampaignSections.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <memory>

using namespace CoopSession;

namespace
{
// How often a section is read, in milliseconds: on the map, and while a sector is loaded.
// Zero = not then. In a battle nobody has the laptop open and the mercs change with
// every step; the shop reads the rest.
struct Pace { std::uint16_t map; std::uint16_t sector; };
constexpr std::array<Pace, CoopCampaignSectionCount> Paces{{
	{5000, 5000}, // Options
	{1000, 2000}, // World
	{2000, 5000}, // Availability
	{2000, 5000}, // Shipments
	{1000, 2000}, // Laptop
	{2000, 5000}, // Profiles
	{1000, 2000}, // Mail
	{1000, 2000}, // Finances
	{2000, 5000}, // History
	{2000, 5000}, // Files
	{2000, 0}     // Mercs
}};

struct Stream
{
	CoopCampaignSectionSource source;
	std::array<std::uint64_t, CoopCampaignSectionCount> readAt{};
	std::array<bool, CoopCampaignSectionCount> complained{};
	bool touched = true;
	struct Seat { PeerIdentity player{}; CoopCampaignSectionSeat seat; };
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
	const PeerIdentity nobody{};
	if (player == nobody) return nullptr;
	for (Stream::Seat& seat : stream.seats)
		if (seat.player == player) return &seat.seat;
	for (Stream::Seat& seat : stream.seats)
		if (seat.player == nobody) { seat.player = player; return &seat.seat; }
	return nullptr;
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

void ReadSections(Stream& stream, bool strategic, std::uint64_t now)
{
	for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
	{
		const std::uint64_t pace = strategic ? Paces[i].map : Paces[i].sector;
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
	ReadSections(stream, view.strategic, now);
	seat->publish(stream.source, view.connection, now, book);
}

CoopBookAnswer RunDedicatedCoopSectionsHave(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopCampaignSectionSeat* const seat = SeatFor(TheStream(), view.player);
	return MakeCoopBookAnswer(seat && seat->have(order.bytes) ? CoopBookOutcome::Applied : CoopBookOutcome::Invalid);
}

void TouchDedicatedCoopSections() noexcept
{
	TheStream().touched = true;
}
