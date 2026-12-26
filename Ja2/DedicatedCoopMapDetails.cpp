#include "DedicatedCoopMapDetails.h"

#include "DedicatedCoopAssignments.h"

#include "Campaign Types.h"
#include "Tactical Save.h"
#include "finances.h"
#include "strategic.h"
#include "strategicmap.h"

#include <algorithm>
#include <cstdint>

using namespace CoopSession;

CoopMapDetails CaptureDedicatedCoopMapDetails()
{
	CoopMapDetails details;
	// Stock counts the facilities' costs and the mercs' pay over its map screen's list.
	KeepDedicatedCoopCharactersList();
	details.dailyIncome = GetProjectedTotalDailyIncome();
	details.dailyExpenses = GetProjectedExpenses();
	const std::size_t sectors = (std::min)(details.otherMap.size(), SectorInfo.size());
	for (std::size_t sector = 0; sector < sectors; ++sector)
		details.otherMap[sector] = (SectorInfo[sector].uiFlags & SF_ALREADY_VISITED) != 0 &&
			(SectorInfo[sector].uiFlags & SF_USE_ALTERNATE_MAP) != 0;
	for (const UNDERGROUND_SECTORINFO* below = gpUndergroundSectorInfoHead; below; below = below->next)
	{
		// Where nobody has been stays black on stock's map: the players do not hear of it.
		if (!below->fVisited || below->ubSectorX < 1 || below->ubSectorX > 16 || below->ubSectorY < 1 ||
			below->ubSectorY > 16 || below->ubSectorZ < 1 || below->ubSectorZ > CoopMapDeepestLevel) continue;
		CoopUndergroundSector sector;
		sector.level = below->ubSectorZ;
		sector.sector = static_cast<std::uint8_t>(SECTOR(below->ubSectorX, below->ubSectorY));
		sector.otherMap = (below->uiFlags & SF_USE_ALTERNATE_MAP) != 0;
		sector.creatures = below->ubNumCreatures > 0;
		sector.items = static_cast<std::uint16_t>((std::min<UINT32>)(UINT16_MAX,
			GetNumberOfVisibleWorldItemsFromSectorStructureForSector(below->ubSectorX, below->ubSectorY,
				static_cast<INT8>(below->ubSectorZ))));
		details.below.push_back(sector);
	}
	std::sort(details.below.begin(), details.below.end());
	details.below.erase(std::unique(details.below.begin(), details.below.end(),
		[](const CoopUndergroundSector& left, const CoopUndergroundSector& right) { return !(left < right); }),
		details.below.end());
	return details;
}

void WriteDedicatedCoopMapDetails(const CoopBookView& view, CoopBookPublisher& book)
{
	// While the campaign may not be read, the last page stands.
	if (!view.strategic && !view.tactical) return;
	CoopBookWriter page;
	if (!WriteCoopMapDetails(CaptureDedicatedCoopMapDetails(), page) ||
		!book.write(CoopBookChapter::Country, CoopMapDetailsPage, page.bytes()))
		book.truncate(CoopBookChapter::Country, CoopMapDetailsPage);
}
