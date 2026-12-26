#include "DedicatedCoopQuestions.h"

#include "DedicatedCoopAssignments.h"
#include "DedicatedCoopMapBoxes.h"
#include "Overhead.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"

#include <cstdio>
#include <utility>

namespace
{
std::optional<DedicatedCoopQuestionSaveState> staged;

bool OnTheTeam(const TacticalActor& merc) noexcept
{
	return merc.roster().active() && merc.roster().team() == OUR_TEAM && !(merc.status().flags() & SOLDIER_VEHICLE) &&
		merc.identity().profile() != NO_PROFILE && merc.identity().profile() < NUM_PROFILES;
}
}

TacticalEntityId DedicatedCoopMercOfProfile(std::uint16_t profile) noexcept
{
	auto& repository = GetJa2SoldierRepository();
	const std::size_t first = gTacticalStatus.Team[OUR_TEAM].bFirstID.i, last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	for (std::size_t slot = first; slot <= last && slot < repository.capacity(); ++slot)
	{
		const TacticalActor* const merc = repository.resolve(slot);
		if (merc && OnTheTeam(*merc) && merc->identity().profile() == profile) return GetJa2TacticalEntityId(*merc);
	}
	return {};
}

bool DedicatedCoopProfileOfMerc(TacticalEntityId identity, std::uint16_t& profile) noexcept
{
	const TacticalActor* const merc = identity.valid() ? ResolveJa2TacticalEntity(identity) : nullptr;
	if (!merc || !OnTheTeam(*merc)) return false;
	profile = static_cast<std::uint16_t>(merc->identity().profile());
	return true;
}

bool CaptureDedicatedCoopQuestions(std::optional<DedicatedCoopQuestionSaveState>& output) noexcept
{
	output.reset();
	try
	{
		// Saved again before the session began: nobody has been asked in the meantime.
		if (staged) { output = staged; return true; }
		DedicatedCoopQuestionSaveState state;
		CaptureDedicatedCoopLeavingGear(state);
		CaptureDedicatedCoopAssignQuestions(state);
		if (state.empty()) return true;
		// A campaign is worth more than an open question.
		if (ValidDedicatedCoopQuestionSaveState(state)) output = std::move(state);
		return true;
	}
	catch (...) { output.reset(); return false; }
}

void StageDedicatedCoopQuestions(std::optional<DedicatedCoopQuestionSaveState>&& saved) noexcept { staged = std::move(saved); }

void BeginDedicatedCoopQuestions() noexcept
{
	ClearDedicatedCoopMapBoxes();
	ForgetDedicatedCoopAssignQuestions();
	if (!staged) return;
	const auto saved = std::move(*staged);
	staged.reset();
	try
	{
		RestoreDedicatedCoopLeavingGear(saved);
		RestoreDedicatedCoopAssignQuestions(saved);
		std::printf("[dedicated] the save's open questions are asked again: %zu leaving, %zu prisoners, %zu training\n",
			saved.leaving.size(), saved.prisoners.size(), saved.trainings.size());
	}
	catch (...) { std::printf("[dedicated] the save's open questions could not be asked again\n"); }
	std::fflush(stdout);
}
