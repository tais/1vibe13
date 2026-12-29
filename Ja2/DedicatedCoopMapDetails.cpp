#include "DedicatedCoopMapDetails.h"

#include "DedicatedCoopAssignments.h"

#include "Campaign Types.h"
#include "Tactical Save.h"
#include "finances.h"
#include "strategic.h"
#include "strategicmap.h"

#include <algorithm>
#include <cstddef>

using namespace CoopSession;

namespace
{
// Nobody hears of a sector the team has not been in.
bool OtherMap(UINT32 flags, bool visited = false) noexcept
{
	return (visited || (flags & SF_ALREADY_VISITED) != 0) && (flags & SF_USE_ALTERNATE_MAP) != 0;
}
}

CoopMapDetails CaptureDedicatedCoopMapDetails()
{
	CoopMapDetails details;
	// Stock counts the facilities' costs and the mercs' pay over its map screen's list.
	KeepDedicatedCoopCharactersList();
	details.dailyIncome = GetProjectedTotalDailyIncome();
	details.dailyExpenses = GetProjectedExpenses();
	const std::size_t sectors = (std::min)(CoopMapDetailsSectors, SectorInfo.size());
	for (std::size_t sector = 0; sector < sectors; ++sector)
		details.otherMap[0][sector] = OtherMap(SectorInfo[sector].uiFlags);
	std::size_t seen = 0;
	for (const UNDERGROUND_SECTORINFO* below = gpUndergroundSectorInfoHead; below && seen < 1024; below = below->next, ++seen)
	{
		if (below->ubSectorX < 1 || below->ubSectorX > 16 || below->ubSectorY < 1 || below->ubSectorY > 16 ||
			below->ubSectorZ < 1 || below->ubSectorZ >= details.otherMap.size()) continue;
		details.otherMap[below->ubSectorZ][SECTOR(below->ubSectorX, below->ubSectorY)] =
			OtherMap(below->uiFlags, below->fVisited != FALSE);
	}
	return details;
}

void WriteDedicatedCoopMapDetails(const CoopBookView& view, CoopBookPublisher& book)
{
	// While the campaign may not be read, the last page stands.
	if (!view.strategic && !view.tactical) return;
	CoopBookWriter page;
	WriteCoopMapDetails(CaptureDedicatedCoopMapDetails(), page);
	(void)book.write(CoopBookChapter::Country, CoopMapDetailsPage, page.bytes());
}
