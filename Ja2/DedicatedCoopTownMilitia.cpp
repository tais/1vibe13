#include "DedicatedCoopRoutes.h"

#include "Campaign Types.h"
#include "GameSettings.h"
#include "TacticalWorldAdapter.h"
#include "Militia Control.h"
#include "MilitiaIndividual.h"
#include "Queen Command.h"
#include "Strategic Town Loyalty.h"
#include "Town Militia.h"
#include "strategic.h"
#include "strategicmap.h"
#include "mapscreen.h"

#include <algorithm>
#include <cstdio>

extern INT16 sBaseSectorList[];
extern STR16 pMilitiaString[];
BOOLEAN CanRedistributeMilitiaInSector(INT16 sClickedSectorX, INT16 sClickedSectorY, INT8 bClickedTownId);

using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookChapter;
using CoopSession::CoopBookOutcome;
using CoopSession::CoopRouteSector;
using CoopSession::CoopTownMilitiaRanks;
using CoopSession::CoopTownMilitiaSector;
using CoopSession::MakeCoopBookAnswer;

namespace
{
std::uint8_t Byte(UINT32 value) noexcept { return static_cast<std::uint8_t>((std::min)(value, static_cast<UINT32>(255))); }

CoopTownMilitiaSector SectorNow(CoopRouteSector at)
{
	CoopTownMilitiaSector sector;
	sector.sector = at;
	sector.training = MilitiaTrainingAllowedInSector(at.x, at.y, 0) != FALSE;
	sector.peaceful = SectorOursAndPeaceful(at.x, at.y, 0) != FALSE;
	sector.controlled = !StrategicMap[CALCULATE_STRATEGIC_INDEX(at.x, at.y)].fEnemyControlled && !NumHostilesInSector(at.x, at.y, 0);
	UINT32 stationary = 0;
	for (UINT8 rank = 0; rank < CoopTownMilitiaRanks; ++rank)
	{
		const UINT32 count = MilitiaInSectorOfRankStationary(at.x, at.y, rank);
		stationary += count;
		sector.count[rank] = Byte(count);
	}
	// Groups on their way through take up room, but nobody can move them here.
	const UINT32 all = NumNonPlayerTeamMembersInSector(at.x, at.y, MILITIA_TEAM);
	sector.onTheMove = Byte(all > stationary ? all - stationary : 0);
	return sector;
}

bool LoadedSector(CoopRouteSector at) noexcept
{
	return IsJa2TacticalWorldLoaded() && gbWorldSectorZ == 0 && at == CoopRouteSector{static_cast<std::uint8_t>(gWorldSectorX),
		static_cast<std::uint8_t>(gWorldSectorY)};
}

// The sectors of a town in stock's own order (HandleEveningOutOfTroopsAmongstSectors).
std::vector<CoopTownMilitiaSector> SectorsOf(UINT8 town)
{
	std::vector<CoopTownMilitiaSector> sectors;
	for (INT32 i = 0; pTownNamesList[i] != 0 && sectors.size() < CoopSession::MaximumCoopTownSectors; ++i)
	{
		if (pTownNamesList[i] != town) continue;
		const CoopRouteSector at{static_cast<std::uint8_t>(pTownLocationsList[i] % MAP_WORLD_X),
			static_cast<std::uint8_t>(pTownLocationsList[i] / MAP_WORLD_X)};
		if (at.valid()) sectors.push_back(SectorNow(at));
	}
	return sectors;
}
}

void WriteDedicatedCoopTownsMilitia(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	CoopSession::CoopTownsMilitia value;
	CoopSession::CoopBookWriter page;
	if (view.map())
	{
		value.mostPerSector = static_cast<std::uint16_t>((std::min)(static_cast<UINT32>(gGameExternalOptions.iMaxMilitiaPerSector),
			static_cast<UINT32>(UINT16_MAX)));
		// gfHiddenTown is TRUE for a town the team knows.
		for (UINT8 town = FIRST_TOWN; town < NUM_TOWNS && town < MAX_TOWNS; ++town)
		{
			if (!gfHiddenTown[town]) continue;
			CoopSession::CoopTownMilitia row;
			row.town = town;
			row.base = static_cast<std::uint8_t>(sBaseSectorList[town - 1]);
			row.sectors = SectorsOf(town);
			if (row.sectors.empty()) continue;
			row.fighting = !CanRedistributeMilitiaInSector(row.sectors.front().sector.x, row.sectors.front().sector.y, static_cast<INT8>(town));
			value.towns.push_back(std::move(row));
		}
		for (UINT8 site = 0; site < NUMBER_OF_SAMS && site < MAX_NUMBER_OF_SAMS; ++site)
		{
			const INT16 at = pSamList[site];
			if (fSamSiteFound[site] && at >= 0 && at < 256 && value.samSites.size() < 16)
				value.samSites.push_back(CoopRouteSector::Unpacked(static_cast<std::uint8_t>(at)));
		}
		CoopSession::WriteCoopTownsMilitia(value, page);
	}
	(void)book.write(CoopBookChapter::Routes, CoopSession::CoopTownMilitiaPage, page.bytes());
}

// What stock's militia box does while it is open, all at once when it is closed: the
// player's pieces may have been on the cursor, but on the server nobody is ever gone.
CoopBookAnswer RunDedicatedCoopTownMilitiaOrder(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	CoopSession::CoopTownMilitiaOrder spread;
	if (!CoopSession::ReadCoopTownMilitiaOrder(order.bytes, spread)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.map()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	if (spread.town < FIRST_TOWN || spread.town >= NUM_TOWNS || spread.town >= MAX_TOWNS || !gfHiddenTown[spread.town] ||
		!MilitiaTrainingAllowedInTown(static_cast<INT8>(spread.town)))
		return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!CanRedistributeMilitiaInSector(spread.rows.front().sector.x, spread.rows.front().sector.y, static_cast<INT8>(spread.town)))
		return MakeCoopBookAnswer(CoopBookOutcome::Refused, pMilitiaString[2]);
	std::array<UINT32, CoopTownMilitiaRanks> before{}, after{};
	const BOOLEAN changedBefore = gfStrategicMilitiaChangesMade;
	bool loaded = false;
	for (const auto& row : spread.rows)
	{
		if (GetTownIdForSector(row.sector.x, row.sector.y) != spread.town) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		const CoopTownMilitiaSector now = SectorNow(row.sector);
		if (now.count != row.before) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		if (row.count == row.before) continue;
		const bool here = LoadedSector(row.sector);
		loaded = loaded || here;
		if (!now.peaceful || (here && !view.securedSector)) return MakeCoopBookAnswer(CoopBookOutcome::Refused, pMilitiaString[2]);
		UINT32 total = now.onTheMove, wanted = now.onTheMove;
		for (std::size_t rank = 0; rank < CoopTownMilitiaRanks; ++rank)
		{
			total += row.before[rank]; wanted += row.count[rank];
			before[rank] += row.before[rank]; after[rank] += row.count[rank];
		}
		if (wanted > total && wanted > static_cast<UINT32>(gGameExternalOptions.iMaxMilitiaPerSector))
			return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	}
	std::array<UINT16, CoopTownMilitiaRanks> gone{};
	for (std::size_t rank = 0; rank < CoopTownMilitiaRanks; ++rank)
	{
		if (after[rank] > before[rank]) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		gone[rank] = static_cast<UINT16>(before[rank] - after[rank]);
	}
	const bool some = gone[GREEN_MILITIA] || gone[REGULAR_MILITIA] || gone[ELITE_MILITIA];
	if (some != spread.disband) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	// Everybody is picked up before anybody is put down, as with stock's cursor.
	UINT8 left = 0;
	for (const auto& row : spread.rows)
		for (UINT8 rank = 0; rank < CoopTownMilitiaRanks; ++rank)
			if (row.count[rank] < row.before[rank])
			{
				const UINT16 number = static_cast<UINT16>(row.before[rank] - row.count[rank]);
				StrategicRemoveMilitiaFromSector(row.sector.x, row.sector.y, rank, number);
				PickIndividualMilitia(row.sector.packed(), rank, number);
				left = row.sector.packed();
			}
	for (const auto& row : spread.rows)
		for (UINT8 rank = 0; rank < CoopTownMilitiaRanks; ++rank)
			if (row.count[rank] > row.before[rank])
			{
				const UINT16 number = static_cast<UINT16>(row.count[rank] - row.before[rank]);
				StrategicAddMilitiaToSector(row.sector.x, row.sector.y, rank, number);
				DropIndividualMilitia(row.sector.packed(), rank, number);
			}
	if (some)
	{
		// MilitiaDisbandYesNoBoxCallback, with the YES the player gave.
		const UINT32 worth = gone[GREEN_MILITIA] + 2u * gone[REGULAR_MILITIA] + 3u * gone[ELITE_MILITIA];
		DecrementTownLoyalty(static_cast<INT8>(spread.town), (LOYALTY_BONUS_FOR_TOWN_TRAINING * worth) /
			(std::max)(static_cast<UINT32>(1), static_cast<UINT32>(gGameExternalOptions.iTrainingSquadSize)));
		DisbandIndividualMilitia(left, gone[GREEN_MILITIA], gone[REGULAR_MILITIA], gone[ELITE_MILITIA]);
	}
	// Stock's box puts them on the field of the loaded sector when it closes; any other
	// sector gets them when it loads.
	if (loaded) ResetMilitia();
	else if (IsJa2TacticalWorldLoaded()) gfStrategicMilitiaChangesMade = changedBefore;
	std::printf("[dedicated] militia of town %u spread: sectors=%zu; disbanded=%u,%u,%u\n", unsigned(spread.town), spread.rows.size(),
		unsigned(gone[GREEN_MILITIA]), unsigned(gone[REGULAR_MILITIA]), unsigned(gone[ELITE_MILITIA]));
	std::fflush(stdout);
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}
