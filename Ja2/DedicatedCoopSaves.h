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

// Whether something the players asked to save is not saved yet. Tells them when it has to
// wait, and forgets it when iron man allows no save any more.
bool DedicatedCoopSaveWaits(std::uint64_t nowMilliseconds);
// Copies the campaign's newest checkpoint for everything they asked, and says how it went;
// null when it could not be made.
void FinishDedicatedCoopSaves(DedicatedCampaignCheckpointReader* checkpoint);
// They are not saved after all.
void DropDedicatedCoopSaves(const wchar_t* why);
// Extreme iron man allows a save in one minute of the day only: the clock stops there.
void TellDedicatedCoopSavingHour();
// Over the oldest of the server's own saves, but never over the one being loaded.
bool KeepDedicatedCoopAutoSave(DedicatedCampaignCheckpointReader& checkpoint);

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
