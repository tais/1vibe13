#ifndef MULTIPLAYER_COOP_CAMPAIGN_SECTIONS_H
#define MULTIPLAYER_COOP_CAMPAIGN_SECTIONS_H

#include "CoopBook.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// The part of the campaign that stock's laptop, shop and map screens read, copied to every
// player: the server cuts it into sections (the laptop's records, the profiles, the mail,
// the team and so on), and a client fills stock's own data with them, so that stock's own
// screens show what is true.
//
// The bytes travel as pages of the chapter Campaign of the shared book. A section has a
// fixed range of pages, each with one block of its bytes, packed; the last page is the
// index, with every section's size and every block's hash. Pages go out by number, so
// whoever has the index has everything it names. Only blocks that changed are sent.
//
// After a lost connection the client tells which blocks it still has (the order Have),
// and gets only what differs. The hash decides, so it does not matter which campaign,
// or which run of the server, a block came from.
namespace CoopSession
{
// What a section holds is in Ja2/CoopCampaignSectionData.cpp.
enum class CoopCampaignSection : std::uint8_t
{
	Options = 0, World = 1, Availability = 2, Shipments = 3, Laptop = 4, Profiles = 5,
	Mail = 6, Finances = 7, History = 8, Files = 9, Mercs = 10,
	Company = 11, Intel = 12, Battles = 13, Militia = 14,
	Count = 15
};
inline constexpr std::size_t CoopCampaignSectionCount = static_cast<std::size_t>(CoopCampaignSection::Count);

// A packed block is never larger than one byte more than this: it always fits a page.
inline constexpr std::size_t CoopCampaignBlockBytes = 32000;
static_assert(CoopCampaignBlockBytes + 1 <= MaximumCoopBookPageBytes);

struct CoopCampaignPageRange { std::uint8_t first; std::uint8_t count; };
inline constexpr std::array<CoopCampaignPageRange, CoopCampaignSectionCount> CoopCampaignPageRanges{{
	{0, 1}, {1, 2}, {3, 1}, {4, 4}, {8, 16}, {24, 80}, {104, 20}, {124, 24}, {148, 16}, {164, 4}, {168, 48},
	{216, 1}, {217, 2}, {219, 8}, {227, 8}
}};
// Pages 235 to 249 are free for the sections of later screens.
inline constexpr std::size_t MaximumCoopCampaignBlocks = 250;
inline constexpr std::uint8_t CoopCampaignIndexPage = 255;
constexpr bool CoopCampaignPageRangesFit() noexcept
{
	std::size_t next = 0;
	for (const CoopCampaignPageRange& range : CoopCampaignPageRanges)
	{
		if (range.first < next || !range.count) return false;
		next = static_cast<std::size_t>(range.first) + range.count;
	}
	return next <= MaximumCoopCampaignBlocks;
}
static_assert(CoopCampaignPageRangesFit(), "two sections share a page");

constexpr std::size_t MaximumCoopCampaignSectionBytes(CoopCampaignSection section) noexcept
{
	return CoopCampaignPageRanges[static_cast<std::size_t>(section)].count * CoopCampaignBlockBytes;
}

// The one order of this chapter that belongs to the stream itself: four bytes of the hash
// of every block the client holds, zero for a page it has nothing of.
inline constexpr std::uint16_t CoopCampaignHaveOrder = CoopBookOrderKind(CoopBookChapter::Campaign, 0);
static_assert(MaximumCoopCampaignBlocks * 4 <= MaximumCoopBookOrderBytes);

// Never zero.
std::uint64_t CoopCampaignBlockHash(const std::uint8_t* bytes, std::size_t size) noexcept;
constexpr std::uint32_t CoopCampaignShortHash(std::uint64_t hash) noexcept
{
	const std::uint32_t value = static_cast<std::uint32_t>(hash ^ (hash >> 32));
	return value ? value : 1u;
}

// Most of these bytes are zero, so runs of zeros are left out.
void PackCoopCampaignBlock(const std::uint8_t* bytes, std::size_t size, std::vector<std::uint8_t>& packed);
bool UnpackCoopCampaignBlock(const std::vector<std::uint8_t>& packed, std::vector<std::uint8_t>& bytes);

// What the index page says.
struct CoopCampaignIndex
{
	struct Section
	{
		bool known = false;
		std::uint32_t bytes = 0;
		std::vector<std::uint64_t> blocks;
	};
	std::array<Section, CoopCampaignSectionCount> sections;
	// The last order of this player whose changes are in these sections: its answer comes
	// before the pages do.
	std::uint64_t order = 0;
};
void WriteCoopCampaignIndex(const CoopCampaignIndex& index, CoopBookWriter& page);
bool ReadCoopCampaignIndex(const std::vector<std::uint8_t>& page, CoopCampaignIndex& index);

// Server: the sections as they are now, the same for every player.
class CoopCampaignSectionSource
{
public:
	// False when the section is larger than its pages: then the old one stays.
	bool put(CoopCampaignSection section, const std::vector<std::uint8_t>& bytes);
	// Goes up with every change; 0 = nothing was put yet.
	std::uint64_t revision() const noexcept { return revision_; }
	const CoopCampaignIndex& index() const noexcept { return index_; }
	const std::vector<std::uint8_t>& bytes(CoopCampaignSection section) const noexcept
	{
		return raw_[static_cast<std::size_t>(section)];
	}
	// The packed block of a page, or null.
	const std::vector<std::uint8_t>* packed(std::size_t page) const noexcept;
	void clear() { *this = {}; }

private:
	std::uint64_t revision_ = 0;
	CoopCampaignIndex index_;
	std::array<std::vector<std::uint8_t>, CoopCampaignSectionCount> raw_;
	std::array<std::vector<std::uint8_t>, MaximumCoopCampaignBlocks> packed_;
};

// Server: what one player already has, and so need not be sent.
class CoopCampaignSectionSeat
{
public:
	// How long a new connection may take to say what the client still has.
	static constexpr std::uint64_t PatienceMilliseconds = 5000;

	void publish(const CoopCampaignSectionSource& source, std::uint64_t connection, std::uint64_t nowMilliseconds,
		CoopBookPublisher& book);
	// The order Have. False when it is not one.
	bool have(const std::vector<std::uint8_t>& order);
	// This order of the player changed the campaign; the sections are read again before the
	// next publish.
	void applied(std::uint64_t order) noexcept { order_ = order; }

private:
	std::uint64_t order_ = 0, writtenOrder_ = 0;
	std::uint64_t connection_ = 0, since_ = 0, written_ = 0;
	bool started_ = false, told_ = false;
	std::array<std::uint32_t, MaximumCoopCampaignBlocks> held_{};
};

// Client: the sections as the server last sent them. They stay when the connection breaks.
class CoopCampaignSectionStore
{
public:
	// `page(number)` gives the bytes of a page of the chapter, or null. True when some
	// section changed. Asked only when the index page changed.
	template <class Page>
	bool receive(Page&& page)
	{
		const std::vector<std::uint8_t>* const indexPage = page(CoopCampaignIndexPage);
		CoopCampaignIndex index;
		if (!indexPage || !ReadCoopCampaignIndex(*indexPage, index)) return false;
		bool changed = false;
		incomplete_ = false;
		for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
			changed |= receiveSection(i, index.sections[i], [&](std::uint8_t number) { return page(number); });
		received_ = true;
		if (!incomplete_) order_ = index.order;
		return changed;
	}
	// The section's bytes, false while it is not here in full.
	bool section(CoopCampaignSection section, std::vector<std::uint8_t>& bytes) const;
	// Goes up with every change of the section; 0 = never had it.
	std::uint64_t revision(CoopCampaignSection section) const noexcept
	{
		return sections_[static_cast<std::size_t>(section)].revision;
	}
	// Every section the server knows is here in full.
	bool complete() const noexcept { return received_ && !incomplete_; }
	// A block is missing that the server thinks this client has: tell it again.
	bool incomplete() const noexcept { return incomplete_; }
	// What this order changed is here.
	bool has(std::uint64_t order) const noexcept { return order_ >= order; }
	// Another server may count the orders from one again.
	void disconnected() noexcept { order_ = 0; }
	void writeHave(CoopBookWriter& order) const;
	void clear() { *this = {}; }

private:
	struct Block { std::uint64_t hash = 0; std::vector<std::uint8_t> bytes; };
	struct Section { bool known = false; std::uint32_t bytes = 0; std::uint32_t blocks = 0; std::uint64_t revision = 0; };

	template <class Page>
	bool receiveSection(std::size_t which, const CoopCampaignIndex::Section& wanted, Page&& page)
	{
		if (!wanted.known) return false;
		const std::size_t first = CoopCampaignPageRanges[which].first;
		// All or nothing: a section is replaced only when every new block is here.
		std::vector<Block> fresh(wanted.blocks.size());
		for (std::size_t i = 0; i < wanted.blocks.size(); ++i)
		{
			if (blocks_[first + i].hash == wanted.blocks[i]) continue;
			const std::vector<std::uint8_t>* const packed = page(static_cast<std::uint8_t>(first + i));
			const std::size_t size = (std::min)(CoopCampaignBlockBytes, wanted.bytes - i * CoopCampaignBlockBytes);
			if (!packed || !UnpackCoopCampaignBlock(*packed, fresh[i].bytes) || fresh[i].bytes.size() != size ||
				CoopCampaignBlockHash(fresh[i].bytes.data(), size) != wanted.blocks[i])
			{
				incomplete_ = true;
				return false;
			}
			fresh[i].hash = wanted.blocks[i];
		}
		Section& section = sections_[which];
		bool changed = !section.known || section.bytes != wanted.bytes;
		for (std::size_t i = 0; i < fresh.size(); ++i)
			if (fresh[i].hash) { blocks_[first + i] = std::move(fresh[i]); changed = true; }
		for (std::size_t i = fresh.size(); i < section.blocks; ++i) blocks_[first + i] = {};
		section.known = true;
		section.bytes = wanted.bytes;
		section.blocks = static_cast<std::uint32_t>(fresh.size());
		if (changed) ++section.revision;
		return changed;
	}

	std::array<Block, MaximumCoopCampaignBlocks> blocks_;
	std::array<Section, CoopCampaignSectionCount> sections_;
	bool received_ = false, incomplete_ = false;
	std::uint64_t order_ = 0;
};
}

#endif
