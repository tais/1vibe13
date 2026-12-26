#ifndef JA2_DEDICATED_COOP_SAVES_H
#define JA2_DEDICATED_COOP_SAVES_H

#include "CoopSaveArchive.h"
#include "DedicatedCampaignFilesystem.h"

#include <Multiplayer/CoopBookServer.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// The campaign's saved games on the server (chapter Saves of the shared book): what the
// players save and what the server keeps by itself, and going back to one of them when
// everybody who plays agrees. The runtime makes the saves (DedicatedCoopRuntime.cpp);
// this keeps the copies, the vote and the pages.

// Once, when the campaign is open. A folder that cannot be used is said, not fatal: the
// campaign's own checkpoints do not need it.
bool OpenDedicatedCoopSaves(const std::filesystem::path& campaignDirectory, const DedicatedCampaignIdentity& identity);

struct DedicatedCoopSaveWish
{
	std::uint8_t slot = 0;
	std::wstring name;
	std::uint64_t asked = 0;
	// The players were told that it has to wait.
	bool told = false;
};
// What a player asked to save and is not saved yet; null without.
DedicatedCoopSaveWish* WantedDedicatedCoopSave() noexcept;

// Copies the campaign's newest checkpoint. False when it could not be kept.
bool KeepDedicatedCoopSave(DedicatedCampaignCheckpointReader& checkpoint, std::uint8_t slot, const std::wstring& name);
// Over the oldest of the server's own saves, but never over the one being loaded.
bool KeepDedicatedCoopAutoSave(DedicatedCampaignCheckpointReader& checkpoint);
// The players hear how their save went, and it is no longer wanted.
void FinishDedicatedCoopSave(bool saved);

// Once a frame: who plays now. Ends a question nobody answers.
void ObserveDedicatedCoopSaves(const std::vector<CoopSession::PeerIdentity>& ready, std::uint64_t nowMilliseconds);
// The game everybody agreed to load, a moment after they were told; null without.
const CoopKeptGame* AgreedDedicatedCoopLoad(std::uint64_t nowMilliseconds);
std::filesystem::path DedicatedCoopSaveFile(const CoopKeptGame& game);
// It cannot be loaded after all: everybody plays on.
void CancelDedicatedCoopLoad(const wchar_t* why);

void WriteDedicatedCoopSaves(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer RunDedicatedCoopSave(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopLoad(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopLoadAnswer(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
