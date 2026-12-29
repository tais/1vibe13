#include "CoopSaveArchive.h"

#include <Multiplayer/CoopSha256.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <system_error>
#include <utility>

namespace
{
constexpr std::array<std::uint8_t, 4> Magic{'J', 'C', 'S', 'G'};
constexpr std::uint16_t Version = 1;
constexpr std::size_t DigestBytes = 32;
constexpr std::size_t LargestInfo = 1024;
constexpr std::size_t CopyBytes = 64u * 1024u;

std::string Name(std::uint8_t slot, const char* ending)
{
	std::array<char, 32> name{};
	(void)std::snprintf(name.data(), name.size(), "save-%03u%s", static_cast<unsigned>(slot), ending);
	return name.data();
}

bool WriteWhole(const std::filesystem::path& file, const std::vector<std::uint8_t>& bytes)
{
	std::ofstream output(file, std::ios::binary | std::ios::trunc);
	output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	output.close();
	return !output.fail();
}

bool ReadWhole(const std::filesystem::path& file, std::vector<std::uint8_t>& bytes)
{
	std::error_code error;
	const auto size = std::filesystem::file_size(file, error);
	if (error || !size || size > LargestInfo) return false;
	std::ifstream input(file, std::ios::binary);
	bytes.resize(static_cast<std::size_t>(size));
	input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	return static_cast<std::size_t>(input.gcount()) == bytes.size();
}

bool PlainFile(const std::filesystem::path& file) noexcept
{
	std::error_code error;
	return std::filesystem::is_regular_file(std::filesystem::symlink_status(file, error)) && !error;
}
}

std::vector<std::uint8_t> EncodeCoopKeptGame(const CoopKeptGame& game)
{
	CoopSession::CoopBookWriter output;
	output.raw(Magic.data(), Magic.size());
	output.u16(Version);
	CoopSession::WriteCoopSavedGame(game.shown, output);
	output.u16(static_cast<std::uint16_t>(game.identity.campaignId.size()));
	output.raw(reinterpret_cast<const std::uint8_t*>(game.identity.campaignId.data()), game.identity.campaignId.size());
	output.u8(static_cast<std::uint8_t>(game.identity.mode));
	output.u32(game.identity.runtimeFingerprint.schema);
	output.u64(game.identity.runtimeFingerprint.high);
	output.u64(game.identity.runtimeFingerprint.low);
	output.raw(game.identity.contentManifestSha256.data(), game.identity.contentManifestSha256.size());
	output.u64(game.identity.campaignSeed);
	output.u64(game.worldMinutes);
	output.u64(game.size);
	output.raw(game.sha256.data(), game.sha256.size());
	CoopSession::CoopSha256 digest;
	digest.update(output.bytes().data(), output.size());
	const auto sum = digest.finish();
	output.raw(sum.data(), sum.size());
	return output.bytes();
}

bool DecodeCoopKeptGame(const std::vector<std::uint8_t>& bytes, CoopKeptGame& output)
{
	if (bytes.size() <= Magic.size() + DigestBytes || bytes.size() > LargestInfo) return false;
	const std::size_t body = bytes.size() - DigestBytes;
	CoopSession::CoopSha256 digest;
	digest.update(bytes.data(), body);
	const auto sum = digest.finish();
	if (!std::equal(sum.begin(), sum.end(), bytes.begin() + static_cast<std::ptrdiff_t>(body))) return false;

	CoopSession::CoopBookReader input(bytes.data(), body);
	std::array<std::uint8_t, 4> magic{};
	CoopKeptGame game;
	if (!input.raw(magic.data(), magic.size()) || magic != Magic || input.u16() != Version ||
		!CoopSession::ReadCoopSavedGame(input, game.shown)) return false;
	const std::size_t idBytes = input.count(1);
	if (!idBytes || idBytes > DedicatedCampaignMaximumIdBytes) return false;
	std::array<std::uint8_t, DedicatedCampaignMaximumIdBytes> id{};
	if (!input.raw(id.data(), idBytes)) return false;
	game.identity.campaignId.assign(id.begin(), id.begin() + static_cast<std::ptrdiff_t>(idBytes));
	game.identity.mode = static_cast<DedicatedCampaignMode>(input.u8());
	game.identity.runtimeFingerprint.schema = input.u32();
	game.identity.runtimeFingerprint.high = input.u64();
	game.identity.runtimeFingerprint.low = input.u64();
	(void)input.raw(game.identity.contentManifestSha256.data(), game.identity.contentManifestSha256.size());
	game.identity.campaignSeed = input.u64();
	game.worldMinutes = input.u64();
	game.size = input.u64();
	(void)input.raw(game.sha256.data(), game.sha256.size());
	if (!input.done() || !game.size || game.identity.mode != DedicatedCampaignMode::Coop) return false;
	output = std::move(game);
	return true;
}

bool SameCoopCampaign(const DedicatedCampaignIdentity& left, const DedicatedCampaignIdentity& right) noexcept
{
	// Not its game files: like a saved game of the normal game it goes on with changed ones.
	return left.campaignId == right.campaignId && left.mode == right.mode && left.campaignSeed == right.campaignSeed &&
		left.runtimeFingerprint.schema == right.runtimeFingerprint.schema &&
		left.runtimeFingerprint.high == right.runtimeFingerprint.high &&
		left.runtimeFingerprint.low == right.runtimeFingerprint.low;
}

std::filesystem::path CoopSaveArchive::file(std::uint8_t slot) const { return folder_ / Name(slot, ".sav"); }
std::filesystem::path CoopSaveArchive::info(std::uint8_t slot) const { return folder_ / Name(slot, ".info"); }

const CoopKeptGame* CoopSaveArchive::find(std::uint8_t slot) const noexcept
{
	const auto found = std::find_if(games_.begin(), games_.end(),
		[slot](const CoopKeptGame& game) { return game.shown.slot == slot; });
	return found == games_.end() ? nullptr : &*found;
}

std::uint8_t CoopSaveArchive::nextAutoSlot(std::uint8_t spared) const noexcept
{
	std::uint8_t oldest = CoopSession::CoopFirstAutoSaveSlot;
	std::uint64_t stamp = UINT64_MAX;
	for (std::uint8_t slot = CoopSession::CoopFirstAutoSaveSlot; slot <= CoopSession::CoopLastAutoSaveSlot; ++slot)
	{
		if (slot == spared) continue;
		const CoopKeptGame* const game = find(slot);
		if (!game) return slot;
		if (game->shown.stamp < stamp)
		{
			stamp = game->shown.stamp;
			oldest = slot;
		}
	}
	return oldest;
}

bool CoopSaveArchive::open(const std::filesystem::path& folder) noexcept
{
	games_.clear();
	folder_.clear();
	lastStamp_ = 0;
	try
	{
		if (!folder.is_absolute()) return false;
		std::error_code error;
		if (std::filesystem::create_directory(folder, error))
			std::filesystem::permissions(folder, std::filesystem::perms::owner_all, error);
		// Not through a link: the campaign's folder is private, what a link names may not be.
		if (!std::filesystem::is_directory(std::filesystem::symlink_status(folder, error))) return false;
		folder_ = folder;
		for (unsigned slot = 0; slot <= CoopSession::CoopLastSaveSlot; ++slot)
		{
			const auto at = static_cast<std::uint8_t>(slot);
			std::vector<std::uint8_t> bytes;
			CoopKeptGame game;
			if (!PlainFile(info(at)) || !PlainFile(file(at)) || !ReadWhole(info(at), bytes) ||
				!DecodeCoopKeptGame(bytes, game) || game.shown.slot != at ||
				std::filesystem::file_size(file(at), error) != game.size || error) continue;
			lastStamp_ = (std::max)(lastStamp_, game.shown.stamp);
			games_.push_back(std::move(game));
		}
		return true;
	}
	catch (...)
	{
		return false;
	}
}

bool CoopSaveArchive::keep(CoopKeptGame game, const Read& read) noexcept
{
	try
	{
		const std::uint8_t slot = game.shown.slot;
		if (folder_.empty() || slot > CoopSession::CoopLastSaveSlot || !game.size || !read) return false;
		const std::filesystem::path copy = folder_ / Name(slot, ".new");
		std::error_code error;
		const auto giveUp = [&]() {
			std::filesystem::remove(copy, error);
			return false;
		};
		{
			std::ofstream output(copy, std::ios::binary | std::ios::trunc);
			std::vector<std::uint8_t> bytes(CopyBytes);
			CoopSession::CoopSha256 digest;
			for (std::uint64_t at = 0; at < game.size;)
			{
				const auto part = static_cast<std::size_t>((std::min)(game.size - at, std::uint64_t(bytes.size())));
				if (!read(at, bytes.data(), part)) return giveUp();
				output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(part));
				if (!output) return giveUp();
				digest.update(bytes.data(), part);
				at += part;
			}
			output.close();
			if (output.fail() || digest.finish() != game.sha256) return giveUp();
		}
		game.shown.stamp = lastStamp_ + 1;
		// The old small file goes first and the new one comes last: a cut in between
		// leaves an empty place, never a wrong game under an old name.
		std::filesystem::remove(info(slot), error);
		games_.erase(std::remove_if(games_.begin(), games_.end(),
			[slot](const CoopKeptGame& kept) { return kept.shown.slot == slot; }), games_.end());
		std::filesystem::rename(copy, file(slot), error);
		if (error) return giveUp();
		if (!WriteWhole(copy, EncodeCoopKeptGame(game))) return giveUp();
		std::filesystem::rename(copy, info(slot), error);
		if (error) return giveUp();
		lastStamp_ = game.shown.stamp;
		games_.insert(std::upper_bound(games_.begin(), games_.end(), slot,
			[](std::uint8_t place, const CoopKeptGame& kept) { return place < kept.shown.slot; }), std::move(game));
		return true;
	}
	catch (...)
	{
		return false;
	}
}
