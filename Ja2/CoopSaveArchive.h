#ifndef JA2_COOP_SAVE_ARCHIVE_H
#define JA2_COOP_SAVE_ARCHIVE_H

#include "DedicatedCampaignStore.h"

#include <Multiplayer/CoopSaves.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// The saved games a co-op server keeps beside its campaign, so the players can go back
// to an older one. The campaign itself only has its newest two (DedicatedCampaignStore);
// every place here is a copy of one of those: the save, and a small file that says what
// it is and which bytes belong to it. A copy without its small file is no saved game, so
// one that was cut off can never be loaded.
struct CoopKeptGame
{
	CoopSession::CoopSavedGame shown;
	DedicatedCampaignIdentity identity;
	std::uint64_t worldMinutes = 0;
	std::uint64_t size = 0;
	DedicatedCampaignCheckpointSha256 sha256{};
};

class CoopSaveArchive
{
public:
	// Reads `size` bytes from `offset` of the save to keep.
	using Read = std::function<bool(std::uint64_t offset, std::uint8_t* bytes, std::size_t size)>;

	// The folder is made when it is not there yet. What cannot be read in it is left out.
	bool open(const std::filesystem::path& folder) noexcept;
	// Keeps this save in game.shown.slot, over what was there. The stamp is given here.
	bool keep(CoopKeptGame game, const Read& read) noexcept;

	// In the order of their places.
	const std::vector<CoopKeptGame>& games() const noexcept { return games_; }
	const CoopKeptGame* find(std::uint8_t slot) const noexcept;
	std::filesystem::path file(std::uint8_t slot) const;
	// Where the server's next own save goes: an empty place, else the oldest one's, but
	// never `spared`.
	std::uint8_t nextAutoSlot(std::uint8_t spared = CoopSession::CoopQuickSaveSlot) const noexcept;

private:
	std::filesystem::path info(std::uint8_t slot) const;
	std::filesystem::path folder_;
	std::vector<CoopKeptGame> games_;
	std::uint64_t lastStamp_ = 0;
};

// The small file's bytes, for the tests.
std::vector<std::uint8_t> EncodeCoopKeptGame(const CoopKeptGame& game);
bool DecodeCoopKeptGame(const std::vector<std::uint8_t>& bytes, CoopKeptGame& output);

// Whether both say the same campaign, played with the same version and data of the game.
bool SameCoopCampaign(const DedicatedCampaignIdentity& left, const DedicatedCampaignIdentity& right) noexcept;

#endif
