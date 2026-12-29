#include "DedicatedCoopUnderground.h"

#include "Campaign Types.h"
#include "Queen Command.h"
#include "Tactical Save.h"

#include <Multiplayer/CoopCampaignMap.h>

#include <algorithm>
#include <cstdint>

using namespace CoopSession;

std::vector<CoopUndergroundSector> CaptureDedicatedCoopUnderground()
{
	std::vector<CoopUndergroundSector> sectors;
	std::size_t seen = 0;
	// Stock's list has every place there may be, and nothing bounds it but its end.
	for (const UNDERGROUND_SECTORINFO* place = gpUndergroundSectorInfoHead; place && seen < MaximumCoopUndergroundSectors;
		place = place->next, ++seen)
	{
		// ShadeSubLevelsNotVisited asks the first; the flag comes with the first save of the sector.
		if (!place->fVisited && !(place->uiFlags & SF_ALREADY_VISITED)) continue;
		if (place->ubSectorX < 1 || place->ubSectorX > 16 || place->ubSectorY < 1 || place->ubSectorY > 16 ||
			place->ubSectorZ < 1 || place->ubSectorZ > CoopUndergroundLevels) continue;
		CoopUndergroundSector sector;
		sector.level = place->ubSectorZ;
		sector.sector = static_cast<std::uint8_t>(CoopCampaignMapSector(place->ubSectorX, place->ubSectorY));
		sector.items = static_cast<std::uint16_t>((std::min<UINT32>)(UINT16_MAX,
			GetNumberOfVisibleWorldItemsFromSectorStructureForSector(place->ubSectorX, place->ubSectorY,
				static_cast<INT8>(place->ubSectorZ))));
		sector.lair = place->ubNumCreatures > 0;
		sectors.push_back(sector);
	}
	return sectors;
}

void WriteDedicatedCoopUnderground(const CoopBookView& view, CoopBookPublisher& book)
{
	// While the campaign may not be read, the last page stands.
	if (!view.strategic && !view.tactical) return;
	CoopBookWriter page;
	WriteCoopUnderground(page, CaptureDedicatedCoopUnderground());
	(void)book.write(CoopBookChapter::Country, CoopUndergroundPage, page.bytes());
}
