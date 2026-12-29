#include "DedicatedCoopMercOwners.h"

#include "Overhead.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"

#include <cstdio>
#include <vector>

namespace
{
CoopSession::CoopActorOwnershipLedger* bound = nullptr;
std::optional<DedicatedCoopMercOwnerSaveState> staged;

// Everybody on the team, wherever they are: the sector, another one, or
// between two. A vehicle has a profile too, but belongs to nobody.
std::vector<DedicatedCoopTeamMerc> CurrentTeam()
{
	std::vector<DedicatedCoopTeamMerc> team;
	auto& repository = GetJa2SoldierRepository();
	const std::size_t first = gTacticalStatus.Team[OUR_TEAM].bFirstID.i;
	const std::size_t last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	for (std::size_t slot = first; slot <= last && slot < repository.capacity(); ++slot)
	{
		const TacticalActor* soldier = repository.resolve(slot);
		if (!soldier || !soldier->roster().active() || soldier->roster().team() != OUR_TEAM ||
			(soldier->status().flags() & SOLDIER_VEHICLE)) continue;
		const auto profile = soldier->identity().profile();
		const TacticalEntityId actor = GetJa2TacticalEntityId(*soldier);
		if (profile == NO_PROFILE || profile >= NUM_PROFILES || !actor.valid()) continue;
		team.push_back({static_cast<std::uint16_t>(profile), actor});
	}
	return team;
}
}

void BindDedicatedCoopMercOwners(CoopSession::CoopActorOwnershipLedger* ledger) noexcept
{
	bound = ledger;
	if (!bound || !staged) return;
	const auto saved = std::move(*staged);
	staged.reset();
	try
	{
		const auto team = CurrentTeam();
		const std::size_t mercs = RestoreDedicatedCoopMercOwners(saved, team.data(), team.size(), *bound);
		std::printf("[dedicated] the save knows %zu player(s); %zu of %zu merc(s) wait for the player who led them\n",
			saved.players.size(), mercs, team.size());
	}
	catch (...)
	{
		// Out of memory: the mercs are dealt anew, as for an older save.
		std::printf("[dedicated] the save's merc owners could not be restored; the mercs are dealt anew\n");
	}
	std::fflush(stdout);
}

bool ClaimDedicatedCoopHire(const TacticalEntityId& actor, const CoopSession::PeerIdentity& player) noexcept
{
	return bound && bound->claim(actor, player);
}

bool CaptureDedicatedCoopMercOwners(std::optional<DedicatedCoopMercOwnerSaveState>& output) noexcept
{
	output.reset();
	if (!bound) return true;
	try
	{
		const auto team = CurrentTeam();
		output = CollectDedicatedCoopMercOwners(*bound, team.data(), team.size());
		return !output || ValidDedicatedCoopMercOwnerSaveState(*output);
	}
	catch (...) { output.reset(); return false; }
}

void StageDedicatedCoopMercOwners(std::optional<DedicatedCoopMercOwnerSaveState>&& saved) noexcept { staged = std::move(saved); }
