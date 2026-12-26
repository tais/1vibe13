#ifndef JA2_DEDICATED_COOP_MERC_OWNERS_H
#define JA2_DEDICATED_COOP_MERC_OWNERS_H

#include "DedicatedCoopMercOwnerSaveState.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Multiplayer/CoopActorAssignmentPolicy.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

// A merc on the players' team now: the profile a save can name, and the runtime
// identity the ownership ledger knows them by.
struct DedicatedCoopTeamMerc
{
	std::uint16_t profile = 0;
	TacticalEntityId actor;
};

// Who the team's mercs belong to, as the ledger has it. Nothing when nobody has
// a merc of their own yet. A merc without an owner is left out, and so is one who left
// the team: hired again, they are dealt like any new merc.
inline std::optional<DedicatedCoopMercOwnerSaveState> CollectDedicatedCoopMercOwners(
	const CoopSession::CoopActorOwnershipLedger& ledger, const DedicatedCoopTeamMerc* team, std::size_t count)
{
	static_assert(sizeof(DedicatedCoopSavedPlayer) == sizeof(CoopSession::PeerIdentity), "a player is saved by identity");
	DedicatedCoopMercOwnerSaveState saved;
	// Who never owned one is a new player on another evening too, and gets a share.
	for (std::size_t i = 0; i < ledger.seatedCount(); ++i)
		if (!ledger.guest(i)) saved.players.push_back(ledger.seated(i));
	for (std::size_t i = 0; i < count; ++i)
		if (const auto* owner = ledger.ownerOf(team[i].actor)) saved.players.push_back(*owner);
	std::sort(saved.players.begin(), saved.players.end());
	saved.players.erase(std::unique(saved.players.begin(), saved.players.end()), saved.players.end());
	if (saved.players.empty()) return std::nullopt;
	for (std::size_t i = 0; i < count; ++i)
		if (const auto* owner = ledger.ownerOf(team[i].actor))
			saved.mercs.push_back({team[i].profile, static_cast<std::uint16_t>(
				std::lower_bound(saved.players.begin(), saved.players.end(), *owner) - saved.players.begin())});
	const auto before = [](const DedicatedCoopSavedMercOwner& left, const DedicatedCoopSavedMercOwner& right) {
		return left.profile < right.profile; };
	std::stable_sort(saved.mercs.begin(), saved.mercs.end(), before);
	saved.mercs.erase(std::unique(saved.mercs.begin(), saved.mercs.end(),
		[](const DedicatedCoopSavedMercOwner& left, const DedicatedCoopSavedMercOwner& right) {
			return left.profile == right.profile; }), saved.mercs.end());
	return saved;
}

// Gives a loaded campaign's mercs back to their players in the ledger, before
// anybody is dealt anything. Returns how many mercs that were.
inline std::size_t RestoreDedicatedCoopMercOwners(const DedicatedCoopMercOwnerSaveState& saved,
	const DedicatedCoopTeamMerc* team, std::size_t count, CoopSession::CoopActorOwnershipLedger& ledger) noexcept
{
	std::size_t restored = 0;
	for (std::size_t i = 0; i < count; ++i)
	{
		const auto merc = std::find_if(saved.mercs.begin(), saved.mercs.end(),
			[&](const DedicatedCoopSavedMercOwner& row) { return row.profile == team[i].profile; });
		if (merc == saved.mercs.end() || merc->player >= saved.players.size()) continue;
		const auto& owner = saved.players[merc->player];
		// Players with mercs first: the ledger has room for a limited number.
		ledger.restorePlayer(owner);
		if (ledger.restoreOwner(team[i].actor, owner)) ++restored;
	}
	for (const auto& player : saved.players) ledger.restorePlayer(player);
	return restored;
}

// The running campaign's ledger, or nullptr when it closes. A ledger bound
// after a load takes over the owners that save carried.
void BindDedicatedCoopMercOwners(CoopSession::CoopActorOwnershipLedger* ledger) noexcept;
// Whoever hires a merc at the laptop owns them (CoopActorOwnershipLedger::claim).
bool ClaimDedicatedCoopHire(const TacticalEntityId& actor, const CoopSession::PeerIdentity& player) noexcept;
// For the save being written; nothing bound or nobody dealt captures nothing.
bool CaptureDedicatedCoopMercOwners(std::optional<DedicatedCoopMercOwnerSaveState>& output) noexcept;
// What a loaded campaign carried, or nothing (a save from before 7.3).
void StageDedicatedCoopMercOwners(std::optional<DedicatedCoopMercOwnerSaveState>&& saved) noexcept;

#endif
