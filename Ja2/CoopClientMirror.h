#ifndef COOP_CLIENT_MIRROR_H
#define COOP_CLIENT_MIRROR_H

#include <Multiplayer/CoopCampaignSections.h>

#include <cstdint>
#include <vector>

// The client's copy of the campaign (Multiplayer/CoopCampaignSections.h). It fills stock's own
// data, so that stock's own screens can be shown: the laptop now, the shop and map
// screens later. A screen that uses it asks for Load when it opens and every frame it is
// open, and calls Release when it closes.
//
// Nothing here changes the campaign, and nothing a screen writes into the copy lasts:
// Reload brings back what the server last sent.

// Once a frame, on every co-op screen: takes in the pages that came, and tells the server
// after a new connection what is still here.
void ServeCoopClientMirror() noexcept;

// A mail came that this player has not been told of on the laptop: stock's blinking letter
// on the map's Laptop button.
bool CoopClientNewMail() noexcept;

// What this order of the player's changed is here too: its answer comes first.
bool CoopClientMirrorHas(std::uint64_t order) noexcept;

// Every section the server knows is here, so a screen can be opened.
bool CoopClientMirrorComplete() noexcept;

// Sections that changed are put into stock's data. Between two frames only: a screen must
// not be in the middle of a list. `hold` may ask to leave a section for later (a mail that
// is on the screen); null = none. True when something was replaced.
using CoopClientMirrorHold = bool (*)(CoopSession::CoopCampaignSection section);
bool LoadCoopClientMirror(CoopClientMirrorHold hold = nullptr) noexcept;
// Everything that differs from what the server last sent, whoever changed it.
bool ReloadCoopClientMirror(CoopClientMirrorHold hold = nullptr) noexcept;
// Stock's soldier table is empty again, as the rest of the client expects it.
void ReleaseCoopClientMirror() noexcept;

// What the server last sent of a section, whole and unpacked; false = it is not here.
bool CoopClientMirrorSection(CoopSession::CoopCampaignSection section, std::vector<std::uint8_t>& bytes) noexcept;

#endif
