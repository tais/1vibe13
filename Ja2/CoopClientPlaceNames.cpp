#include "CoopClientPlaceNames.h"

#include "Campaign Init.h"
#include "Campaign Types.h"
#include "strategicmap.h"

#include <algorithm>
#include <iterator>

// Stock's list of the lower sectors (Campaign Init.cpp), not in a header.
extern UNDERGROUND_SECTORINFO* NewUndergroundNode(UINT8 ubSectorX, UINT8 ubSectorY, UINT8 ubSectorZ);

void TellStockWhatTheTeamKnows(const CoopSession::CoopCampaignKnowledge& record) noexcept
{
	const std::size_t sectors = (std::min)(record.sectors.size(), SectorInfo.size());
	for (std::size_t sector = 0; sector < sectors; ++sector)
	{
		UINT32& flags = SectorInfo[sector].uiFlags;
		flags = record.sectors[sector].visited ? flags | SF_ALREADY_VISITED : flags & ~SF_ALREADY_VISITED;
	}
	const std::size_t towns = (std::min)(record.towns.size(), std::size(gfHiddenTown));
	for (std::size_t town = 1; town < towns; ++town)
		gfHiddenTown[town] = record.towns[town].known ? TRUE : FALSE; // stock: TRUE for one that is not hidden
	const std::size_t found = (std::min<std::size_t>)(record.samCount, record.sams.size());
	for (std::size_t site = 0; site < std::size(fSamSiteFound); ++site)
		fSamSiteFound[site] = pSamList[site] >= 0 && std::any_of(record.sams.begin(), record.sams.begin() + found,
			[&](const auto& sam) { return sam.sector == pSamList[site]; }) ? TRUE : FALSE;
}

void TellStockWhatLiesBelow(const std::vector<CoopSession::CoopUndergroundSector>& sectorsBelow,
	const CoopSession::CoopMapDetails& details) noexcept
{
	const std::size_t sectors = (std::min)(details.otherMap[0].size(), SectorInfo.size());
	for (std::size_t sector = 0; sector < sectors; ++sector)
	{
		UINT32& flags = SectorInfo[sector].uiFlags;
		flags = details.otherMap[0][sector] ? flags | SF_USE_ALTERNATE_MAP : flags & ~SF_USE_ALTERNATE_MAP;
	}
	TrashUndergroundSectorInfo();
	for (const auto& known : sectorsBelow)
	{
		UNDERGROUND_SECTORINFO* const below = NewUndergroundNode(static_cast<UINT8>(known.sector % 16 + 1),
			static_cast<UINT8>(known.sector / 16 + 1), known.level);
		if (!below) return;
		below->fVisited = TRUE;
		const bool otherMap = known.level < details.otherMap.size() && details.otherMap[known.level][known.sector];
		below->uiFlags = otherMap ? SF_ALREADY_VISITED | SF_USE_ALTERNATE_MAP : SF_ALREADY_VISITED;
		below->ubNumCreatures = known.lair ? 1 : 0;
		below->uiNumberOfWorldItemsInTempFileThatCanBeSeenByPlayer = known.items;
	}
}
