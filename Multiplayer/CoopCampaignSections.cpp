#include "CoopCampaignSections.h"

#include <algorithm>
#include <cstring>

namespace CoopSession
{
namespace
{
constexpr std::uint8_t StoredBlock = 0, ZeroRunBlock = 1;
constexpr std::uint8_t IndexVersion = 2;
// A shorter run costs more to leave out than to send.
constexpr std::size_t ShortestZeroRun = 6;

constexpr std::size_t BlocksFor(std::size_t bytes) noexcept
{
	return (bytes + CoopCampaignBlockBytes - 1) / CoopCampaignBlockBytes;
}

void Put16(std::vector<std::uint8_t>& output, std::size_t value)
{
	output.push_back(static_cast<std::uint8_t>(value));
	output.push_back(static_cast<std::uint8_t>(value >> 8));
}
}

std::uint64_t CoopCampaignBlockHash(const std::uint8_t* bytes, std::size_t size) noexcept
{
	std::uint64_t hash = 14695981039346656037ull;
	for (std::size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 1099511628211ull;
	return hash ? hash : 1;
}

void PackCoopCampaignBlock(const std::uint8_t* bytes, std::size_t size, std::vector<std::uint8_t>& packed)
{
	packed.assign(1, ZeroRunBlock);
	std::size_t at = 0;
	while (at < size && packed.size() <= size)
	{
		// Bytes as they are, up to a run of zeros worth leaving out.
		std::size_t end = at, zeros = 0;
		while (end < size)
		{
			zeros = 0;
			while (end + zeros < size && !bytes[end + zeros]) ++zeros;
			if (zeros >= ShortestZeroRun || end + zeros == size) break;
			end += zeros ? zeros : 1;
			zeros = 0;
		}
		Put16(packed, end - at);
		packed.insert(packed.end(), bytes + at, bytes + end);
		Put16(packed, zeros);
		at = end + zeros;
	}
	if (packed.size() <= size) return;
	packed.assign(1, StoredBlock);
	packed.insert(packed.end(), bytes, bytes + size);
}

bool UnpackCoopCampaignBlock(const std::vector<std::uint8_t>& packed, std::vector<std::uint8_t>& bytes)
{
	bytes.clear();
	if (packed.empty()) return false;
	if (packed[0] == StoredBlock)
	{
		if (packed.size() - 1 > CoopCampaignBlockBytes) return false;
		bytes.assign(packed.begin() + 1, packed.end());
		return true;
	}
	if (packed[0] != ZeroRunBlock) return false;
	std::size_t at = 1;
	while (at < packed.size())
	{
		if (packed.size() - at < 4) return false;
		const std::size_t literal = packed[at] | static_cast<std::size_t>(packed[at + 1]) << 8;
		at += 2;
		if (packed.size() - at < literal + 2) return false;
		const std::size_t zeros = packed[at + literal] | static_cast<std::size_t>(packed[at + literal + 1]) << 8;
		// Nothing at all would go round for ever; more than a block is not ours.
		if (!(literal + zeros) || bytes.size() + literal + zeros > CoopCampaignBlockBytes) return false;
		bytes.insert(bytes.end(), packed.begin() + static_cast<std::ptrdiff_t>(at),
			packed.begin() + static_cast<std::ptrdiff_t>(at + literal));
		bytes.resize(bytes.size() + zeros, 0);
		at += literal + 2;
	}
	return true;
}

void WriteCoopCampaignIndex(const CoopCampaignIndex& index, CoopBookWriter& page)
{
	page.u8(IndexVersion);
	page.u8(static_cast<std::uint8_t>(CoopCampaignSectionCount));
	page.u64(index.order);
	for (const CoopCampaignIndex::Section& section : index.sections)
	{
		page.flag(section.known);
		page.u32(section.bytes);
		page.u8(static_cast<std::uint8_t>(section.blocks.size()));
		for (const std::uint64_t hash : section.blocks) page.u64(hash);
	}
}

bool ReadCoopCampaignIndex(const std::vector<std::uint8_t>& page, CoopCampaignIndex& index)
{
	CoopBookReader read(page);
	if (read.u8() != IndexVersion || read.u8() != CoopCampaignSectionCount) return false;
	CoopCampaignIndex value;
	value.order = read.u64();
	for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
	{
		CoopCampaignIndex::Section& section = value.sections[i];
		section.known = read.flag();
		section.bytes = read.u32();
		const std::size_t blocks = read.u8();
		if (!read.ok() || blocks > CoopCampaignPageRanges[i].count || blocks != BlocksFor(section.bytes) ||
			(!section.known && section.bytes)) return false;
		section.blocks.resize(blocks);
		for (std::uint64_t& hash : section.blocks)
			if (!(hash = read.u64())) return false;
	}
	if (!read.done()) return false;
	index = std::move(value);
	return true;
}

bool CoopCampaignSectionSource::put(CoopCampaignSection section, const std::vector<std::uint8_t>& bytes)
{
	const std::size_t which = static_cast<std::size_t>(section);
	if (which >= CoopCampaignSectionCount || bytes.size() > MaximumCoopCampaignSectionBytes(section)) return false;
	std::vector<std::uint8_t>& old = raw_[which];
	CoopCampaignIndex::Section& listed = index_.sections[which];
	if (listed.known && old == bytes) return true;
	const std::size_t first = CoopCampaignPageRanges[which].first, blocks = BlocksFor(bytes.size());
	const std::size_t oldBlocks = listed.blocks.size();
	listed.blocks.resize(blocks);
	for (std::size_t i = 0; i < blocks; ++i)
	{
		const std::size_t at = i * CoopCampaignBlockBytes;
		const std::size_t size = (std::min)(CoopCampaignBlockBytes, bytes.size() - at);
		if (i < oldBlocks && old.size() >= at && (std::min)(CoopCampaignBlockBytes, old.size() - at) == size &&
			!std::memcmp(old.data() + at, bytes.data() + at, size)) continue;
		listed.blocks[i] = CoopCampaignBlockHash(bytes.data() + at, size);
		PackCoopCampaignBlock(bytes.data() + at, size, packed_[first + i]);
	}
	for (std::size_t i = blocks; i < oldBlocks; ++i) packed_[first + i].clear();
	old = bytes;
	listed.known = true;
	listed.bytes = static_cast<std::uint32_t>(bytes.size());
	++revision_;
	return true;
}

const std::vector<std::uint8_t>* CoopCampaignSectionSource::packed(std::size_t page) const noexcept
{
	return page < packed_.size() && !packed_[page].empty() ? &packed_[page] : nullptr;
}

void CoopCampaignSectionSeat::publish(const CoopCampaignSectionSource& source, std::uint64_t connection,
	std::uint64_t nowMilliseconds, CoopBookPublisher& book)
{
	// While an order runs, the order Have among them, there is no connection to speak of:
	// that is not a new one, and what it is told now must still stand afterwards.
	if (!connection) return;
	if (!started_ || connection != connection_)
	{
		// A new connection: nothing goes out before the client said what it has.
		started_ = true;
		connection_ = connection;
		since_ = nowMilliseconds;
		told_ = false;
		written_ = 0;
		held_ = {};
		book.truncate(CoopBookChapter::Campaign, 0);
	}
	if (!told_ && nowMilliseconds - since_ < PatienceMilliseconds) return;
	told_ = true;
	if (!source.revision() || (written_ == source.revision() && writtenOrder_ == order_)) return;
	written_ = source.revision();
	writtenOrder_ = order_;
	static const std::vector<std::uint8_t> nothing;
	for (std::size_t which = 0; which < CoopCampaignSectionCount; ++which)
	{
		const CoopCampaignIndex::Section& section = source.index().sections[which];
		for (std::size_t i = 0; i < CoopCampaignPageRanges[which].count; ++i)
		{
			const std::size_t page = CoopCampaignPageRanges[which].first + i;
			const std::vector<std::uint8_t>* bytes = &nothing;
			if (i < section.blocks.size() && source.packed(page))
			{
				if (held_[page] && held_[page] == CoopCampaignShortHash(section.blocks[i])) continue;
				held_[page] = 0;
				bytes = source.packed(page);
			}
			else held_[page] = 0;
			(void)book.write(CoopBookChapter::Campaign, static_cast<std::uint8_t>(page), *bytes);
		}
	}
	CoopCampaignIndex index = source.index();
	index.order = order_;
	CoopBookWriter page;
	WriteCoopCampaignIndex(index, page);
	(void)book.write(CoopBookChapter::Campaign, CoopCampaignIndexPage, page.bytes());
}

bool CoopCampaignSectionSeat::have(const std::vector<std::uint8_t>& order)
{
	if (order.size() % 4 || order.size() / 4 > MaximumCoopCampaignBlocks) return false;
	CoopBookReader read(order);
	std::array<std::uint32_t, MaximumCoopCampaignBlocks> held{};
	for (std::size_t i = 0; i < order.size() / 4; ++i) held[i] = read.u32();
	held_ = held;
	told_ = true;
	// Said again: a block is missing that this seat thought was there.
	written_ = 0;
	return true;
}

bool CoopCampaignSectionStore::section(CoopCampaignSection section, std::vector<std::uint8_t>& bytes) const
{
	const std::size_t which = static_cast<std::size_t>(section);
	if (which >= CoopCampaignSectionCount || !sections_[which].known) return false;
	bytes.clear();
	bytes.reserve(sections_[which].bytes);
	for (std::size_t i = 0; i < sections_[which].blocks; ++i)
	{
		const Block& block = blocks_[CoopCampaignPageRanges[which].first + i];
		bytes.insert(bytes.end(), block.bytes.begin(), block.bytes.end());
	}
	return bytes.size() == sections_[which].bytes;
}

void CoopCampaignSectionStore::writeHave(CoopBookWriter& order) const
{
	std::size_t last = blocks_.size();
	while (last && !blocks_[last - 1].hash) --last;
	for (std::size_t i = 0; i < last; ++i) order.u32(blocks_[i].hash ? CoopCampaignShortHash(blocks_[i].hash) : 0);
}
}
