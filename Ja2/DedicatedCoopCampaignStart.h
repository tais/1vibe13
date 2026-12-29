#ifndef JA2_DEDICATED_COOP_CAMPAIGN_START_H
#define JA2_DEDICATED_COOP_CAMPAIGN_START_H

#include <Multiplayer/CoopBookServer.h>

#include <cstddef>
#include <cstdint>
#include <vector>

// The start of a co-op campaign as in stock (Multiplayer/CoopCampaignStart.h): the
// settings of the new-game screen, and the time at the laptop until the players land.

// Before InitNewGame: the settings the new campaign plays with. They come from the
// player's own single-player settings, as stock's new-game screen starts from them, and
// what the server's owner chose on the command line goes on top. False, with the reason
// on stderr, when the owner chose something this installation cannot play.
bool ChooseDedicatedCoopCampaignOptions() noexcept;
// After InitNewGame, for the server's owner: what V tells the players. Not before, because
// some lines are about the campaign itself (its progress, its reinforcements).
void PrintDedicatedCoopCampaignSettings() noexcept;

// Every frame: the first team is being chosen and these players are here, those whose
// game is still loading the campaign included.
void ObserveDedicatedCoopCampaignStart(const std::vector<CoopSession::PeerIdentity>& present, std::size_t hired,
	std::uint64_t nowMilliseconds);
// Everyone who is here has said they are ready to land.
bool DedicatedCoopFirstTeamLands() noexcept;
// Somebody still shops: hiring takes their "ready" back.
void DedicatedCoopFirstTeamHired(const CoopSession::PeerIdentity& player) noexcept;
// They leave the new game's laptop to land. Stock's I.M.P. then writes to who has no
// character of their own, on the morning of the second day (HandleExit in laptop.cpp).
void LeaveDedicatedCoopFirstLaptop();
// The campaign has begun, or was begun long ago.
void EndDedicatedCoopCampaignStart() noexcept;

// The book's chapter CampaignStart: how far the first team is, and stock's V key.
void WriteDedicatedCoopCampaignStart(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
void WriteDedicatedCoopCampaignSettings(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer RunDedicatedCoopReadyToLand(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);

#endif
