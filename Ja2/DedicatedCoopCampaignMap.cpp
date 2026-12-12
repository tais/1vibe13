#include "DedicatedCoopCampaignMap.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "Map Screen Interface Border.h"
#include "Overhead.h"
#include "SoldierRepository.h"
#include "Strategic Movement.h"
#include "TacticalActor.h"
#include "Town Militia.h"
#include <array>

const char* CaptureDedicatedCoopCampaignMap(CoopSession::CoopCampaignMap& output) noexcept
{
	using namespace CoopSession;
	static_assert(GREEN_MILITIA == 0 && REGULAR_MILITIA == 1 && ELITE_MILITIA == 2 &&
		static_cast<std::size_t>(MAX_MILITIA_LEVELS) == CoopCampaignMilitiaRanks, "stock's militia ranks");
	static_assert(MINIMUM_VALID_X_COORDINATE == 1 && MAXIMUM_VALID_X_COORDINATE == 16 &&
		MINIMUM_VALID_Y_COORDINATE == 1 && MAXIMUM_VALID_Y_COORDINATE == 16, "stock's surface sectors");
	if (SectorInfo.size() < CoopCampaignMapSectors) return "sector table too small";
	// Stock's walks below follow gpGroupList unguarded, and
	// MilitiaInSectorOfRankInGroups reads a militia group's forces unchecked.
	// Check the list first: unique nonzero ids bound it (the groups capture's
	// rule). Other teams' groups are read no further than their team.
	std::array<bool, 256> ids{};
	std::array<bool, CoopCampaignMapSectors> grouped{};
	for (const GROUP* group = gpGroupList; group; group = group->next)
	{
		if (!group->ubGroupID || ids[group->ubGroupID]) return "invalid group list";
		ids[group->ubGroupID] = true;
		if (group->usGroupTeam != MILITIA_TEAM) continue;
		if (!group->pEnemyGroup) return "militia group without forces";
		// MilitiaInSectorOfRankInGroups matches a militia group by x and y
		// alone, on any level.
		if (group->ubSectorX >= 1 && group->ubSectorX <= 16 && group->ubSectorY >= 1 && group->ubSectorY <= 16)
			grouped[CoopCampaignMapSector(group->ubSectorX, group->ubSectorY)] = true;
	}
	// IsAnyOneOnPlayersTeamOnThisAssignment resolves every player slot unchecked.
	auto& repository = GetJa2SoldierRepository();
	const auto first = gTacticalStatus.Team[OUR_TEAM].bFirstID.i;
	const auto last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	if (first > last || last >= repository.capacity()) return "invalid player team bounds";
	for (std::size_t slot = first; slot <= last; ++slot)
	{
		TacticalActor* soldier = repository.resolve(slot);
		if (!soldier || !repository.contains(slot, *soldier)) return "invalid player team slot";
	}
	CoopCampaignMap captured;
	captured.available = true;
	for (INT16 x = MINIMUM_VALID_X_COORDINATE; x <= MAXIMUM_VALID_X_COORDINATE; ++x)
		for (INT16 y = MINIMUM_VALID_Y_COORDINATE; y <= MAXIMUM_VALID_Y_COORDINATE; ++y)
		{
			const std::size_t sector = CoopCampaignMapSector(static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y));
			// MilitiaInSectorOfRank is Stationary + InGroups; InGroups is 0 where no militia group stands.
			for (UINT8 rank = 0; rank < MAX_MILITIA_LEVELS; ++rank)
				captured.militia[sector][rank] = grouped[sector] ? MilitiaInSectorOfRank(x, y, rank) :
					MilitiaInSectorOfRankStationary(x, y, rank);
		}
	captured.anyMilitia = DoesPlayerHaveAnyMilitia() != FALSE;
	captured.militiaTraining = IsAnyOneOnPlayersTeamOnThisAssignment(TRAIN_TOWN) != FALSE;
	captured.sessionEpoch = 1; captured.revision = 1;
	if (!ValidCoopCampaignMap(captured)) return "invalid map projection";
	captured.sessionEpoch = 0; captured.revision = 0;
	output = captured;
	return nullptr;
}
