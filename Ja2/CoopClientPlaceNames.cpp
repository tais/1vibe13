#include "CoopClientPlaceNames.h"

#include "Campaign Types.h"
#include "strategicmap.h"

#include <algorithm>
#include <iterator>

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
